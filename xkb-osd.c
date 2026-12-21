#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <X11/Xatom.h>
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XKBrules.h>
#include <X11/extensions/Xinerama.h>
#include <X11/extensions/shape.h>
#include <cairo-xlib.h>
#include <pango/pangocairo.h>
#include "palette.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum {
    MaxGroups = XkbNumKbdGroups,
    MaxTrackedWindows = 256,
    PadOuter = 14,
    TileGap = 10,
    TileWidth = 136,
    TileHeight = 128,
    OuterRadius = 14,
    TileRadius = 10,
    DefaultDurationMs = 950,
};

typedef struct {
    char code[8];
    char label[64];
} LayoutInfo;

typedef struct {
    double r, g, b;
} Rgb;

typedef struct {
    Window win;
    int group;
    uint64_t stamp;
} WindowGroup;

static volatile sig_atomic_t running = 1;
static WindowGroup tracked[MaxTrackedWindows];
static uint64_t tracked_clock = 0;

static void
handle_signal(int sig)
{
    (void)sig;
    running = 0;
}

static Rgb
parse_hex(const char *hex)
{
    unsigned int v = 0;

    if (hex && hex[0] == '#')
        sscanf(hex + 1, "%x", &v);
    return (Rgb){
        ((v >> 16) & 0xff) / 255.0,
        ((v >> 8) & 0xff) / 255.0,
        (v & 0xff) / 255.0,
    };
}

static int64_t
now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int
osd_duration_ms(void)
{
    const char *raw = getenv("DWM_XKB_OSD_MS");
    char *end = NULL;
    long value;

    if (!raw || !*raw)
        return DefaultDurationMs;
    value = strtol(raw, &end, 10);
    if (*end || value < 150 || value > 5000)
        return DefaultDurationMs;
    return (int)value;
}

static int
per_window_enabled(void)
{
    const char *raw = getenv("DWM_XKB_PER_WINDOW");

    if (!raw || !*raw)
        return 1;
    return strcmp(raw, "0") != 0 && strcmp(raw, "false") != 0;
}

static void
wake_status_bar(void)
{
    const char *fifo = getenv("DWM_STATUS_REFRESH");
    int fd;

    if (!fifo || !*fifo)
        return;
    fd = open(fifo, O_WRONLY | O_NONBLOCK);
    if (fd >= 0) {
        ssize_t unused = write(fd, "\n", 1);
        (void)unused;
        close(fd);
    }
}

static int
get_window_group(Window win)
{
    if (win == None)
        return 0;
    for (int i = 0; i < MaxTrackedWindows; i++) {
        if (tracked[i].win == win) {
            tracked[i].stamp = ++tracked_clock;
            return tracked[i].group;
        }
    }
    return 0;
}

static void
set_window_group(Window win, int group)
{
    int slot = -1;
    uint64_t oldest = UINT64_MAX;

    if (win == None)
        return;
    for (int i = 0; i < MaxTrackedWindows; i++) {
        if (tracked[i].win == win) {
            tracked[i].group = group;
            tracked[i].stamp = ++tracked_clock;
            return;
        }
        if (tracked[i].win == None && slot < 0)
            slot = i;
        else if (tracked[i].stamp < oldest) {
            oldest = tracked[i].stamp;
            if (slot < 0 || tracked[slot].win != None)
                slot = i;
        }
    }
    if (slot >= 0) {
        tracked[slot].win = win;
        tracked[slot].group = group;
        tracked[slot].stamp = ++tracked_clock;
    }
}

static void
forget_window(Window win)
{
    if (win == None)
        return;
    for (int i = 0; i < MaxTrackedWindows; i++) {
        if (tracked[i].win == win) {
            tracked[i].win = None;
            tracked[i].group = 0;
            tracked[i].stamp = 0;
            return;
        }
    }
}

static Window
query_active_window(Display *dpy, Window root, Atom active_atom)
{
    Atom actual_type = None;
    int actual_format = 0;
    unsigned long count = 0, remaining = 0;
    unsigned char *data = NULL;
    Window result = None;

    if (XGetWindowProperty(dpy, root, active_atom, 0, 1, False, XA_WINDOW,
                           &actual_type, &actual_format, &count, &remaining,
                           &data) == Success && data) {
        if (actual_type == XA_WINDOW && actual_format == 32 && count == 1)
            result = *(Window *)data;
        XFree(data);
    }
    return result;
}

static void
short_code_for_token(const char *token, char out[8])
{
    if (strcmp(token, "us") == 0 || strcmp(token, "gb") == 0) {
        strcpy(out, "en");
        return;
    }
    if (strcmp(token, "ara") == 0 || strcmp(token, "ar") == 0) {
        strcpy(out, "ar");
        return;
    }
    size_t n = 0;
    for (const char *p = token; *p && n < 2; p++)
        if (isalnum((unsigned char)*p))
            out[n++] = (char)tolower((unsigned char)*p);
    if (n == 0) {
        strcpy(out, "kb");
        return;
    }
    out[n] = '\0';
}

static void
fallback_label_for_token(const char *token, char out[64])
{
    if (strcmp(token, "us") == 0)
        snprintf(out, 64, "English (US)");
    else if (strcmp(token, "gb") == 0)
        snprintf(out, 64, "English (UK)");
    else if (strcmp(token, "ara") == 0 || strcmp(token, "ar") == 0)
        snprintf(out, 64, "Arabic");
    else if (strcmp(token, "fr") == 0)
        snprintf(out, 64, "French");
    else if (*token)
        snprintf(out, 64, "%.63s", token);
    else
        snprintf(out, 64, "Layout");
}

static int
load_layouts(Display *dpy, LayoutInfo layouts[MaxGroups])
{
    XkbRF_VarDefsRec vd = {0};
    XkbDescPtr xkb = XkbGetKeyboard(dpy, XkbAllComponentsMask, XkbUseCoreKbd);
    char tokens[MaxGroups][32];
    int token_count = 0;
    int group_count = 0;

    memset(tokens, 0, sizeof tokens);
    memset(layouts, 0, sizeof(LayoutInfo) * MaxGroups);

    if (XkbRF_GetNamesProp(dpy, NULL, &vd)) {
        if (vd.layout && *vd.layout) {
            const char *p = vd.layout;
            while (*p && token_count < MaxGroups) {
                const char *comma = strchr(p, ',');
                size_t len = comma ? (size_t)(comma - p) : strlen(p);
                if (len >= sizeof tokens[token_count])
                    len = sizeof tokens[token_count] - 1;
                memcpy(tokens[token_count], p, len);
                tokens[token_count][len] = '\0';
                token_count++;
                if (!comma)
                    break;
                p = comma + 1;
            }
        }
        free(vd.model);
        free(vd.layout);
        free(vd.variant);
        free(vd.options);
    }

    if (xkb && xkb->names) {
        for (int i = 0; i < MaxGroups; i++)
            if (xkb->names->groups[i] != None)
                group_count = i + 1;
    }

    int count = token_count > group_count ? token_count : group_count;
    if (count < 1)
        count = 1;
    if (count > MaxGroups)
        count = MaxGroups;

    for (int i = 0; i < count; i++) {
        char *atom_name = NULL;
        if (xkb && xkb->names && xkb->names->groups[i] != None)
            atom_name = XGetAtomName(dpy, xkb->names->groups[i]);

        if (tokens[i][0]) {
            short_code_for_token(tokens[i], layouts[i].code);
        } else if (atom_name) {
            if (strstr(atom_name, "English"))
                strcpy(layouts[i].code, "en");
            else if (strstr(atom_name, "Arabic"))
                strcpy(layouts[i].code, "ar");
            else
                short_code_for_token(atom_name, layouts[i].code);
        } else {
            snprintf(layouts[i].code, sizeof layouts[i].code, "g%d", i + 1);
        }

        if (atom_name && *atom_name) {
            snprintf(layouts[i].label, sizeof layouts[i].label, "%s", atom_name);
        } else {
            fallback_label_for_token(tokens[i], layouts[i].label);
        }
        if (atom_name)
            XFree(atom_name);
    }

    if (xkb)
        XkbFreeKeyboard(xkb, 0, True);
    return count;
}

static void
rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r)
{
    double d = M_PI / 180.0;

    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -90.0 * d, 0.0 * d);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0 * d, 90.0 * d);
    cairo_arc(cr, x + r, y + h - r, r, 90.0 * d, 180.0 * d);
    cairo_arc(cr, x + r, y + r, r, 180.0 * d, 270.0 * d);
    cairo_close_path(cr);
}

static void
apply_window_shape(Display *dpy, Window win, int w, int h)
{
    Pixmap mask = XCreatePixmap(dpy, win, (unsigned int)w, (unsigned int)h, 1);
    cairo_surface_t *surface = cairo_xlib_surface_create_for_bitmap(
        dpy, mask, DefaultScreenOfDisplay(dpy), w, h);
    cairo_t *cr = cairo_create(surface);

    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 1.0);
    rounded_rect(cr, 0, 0, w, h, OuterRadius);
    cairo_fill(cr);

    cairo_destroy(cr);
    cairo_surface_destroy(surface);

    XShapeCombineMask(dpy, win, ShapeBounding, 0, 0, mask, ShapeSet);
    XShapeCombineRectangles(dpy, win, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted);
    XFreePixmap(dpy, mask);
}

static int
ignore_bad_window(Display *dpy, XErrorEvent *ev)
{
    (void)dpy;
    if (ev->error_code == BadWindow || ev->error_code == BadDrawable)
        return 0;
    return 0;
}

static void
active_monitor_rect(Display *dpy, int screen, Window focus_win,
                    int *mx, int *my, int *mw, int *mh)
{
    Window root = RootWindow(dpy, screen);
    Window root_ret, child_ret;
    int px = 0, py = 0, wx = 0, wy = 0;
    unsigned int mask = 0;
    int have_point = 0;

    *mx = 0;
    *my = 0;
    *mw = DisplayWidth(dpy, screen);
    *mh = DisplayHeight(dpy, screen);

    if (!XineramaIsActive(dpy))
        return;

    int count = 0;
    XineramaScreenInfo *info = XineramaQueryScreens(dpy, &count);
    if (!info || count <= 0) {
        if (info)
            XFree(info);
        return;
    }

    if (focus_win != None) {
        int gx = 0, gy = 0, rx = 0, ry = 0;
        unsigned int gw = 0, gh = 0, bw = 0, depth = 0;
        XErrorHandler prev = XSetErrorHandler(ignore_bad_window);
        Status ok = XGetGeometry(dpy, focus_win, &root_ret, &gx, &gy, &gw, &gh, &bw, &depth);
        if (ok && XTranslateCoordinates(dpy, focus_win, root, 0, 0, &rx, &ry, &child_ret)) {
            px = rx + (int)gw / 2;
            py = ry + (int)gh / 2;
            have_point = 1;
        }
        XSync(dpy, False);
        XSetErrorHandler(prev);
    }

    if (!have_point &&
        XQueryPointer(dpy, root, &root_ret, &child_ret, &px, &py, &wx, &wy, &mask))
        have_point = 1;

    int chosen = 0;
    if (have_point) {
        for (int i = 0; i < count; i++) {
            if (px >= info[i].x_org && px < info[i].x_org + info[i].width &&
                py >= info[i].y_org && py < info[i].y_org + info[i].height) {
                chosen = i;
                break;
            }
        }
    }
    *mx = info[chosen].x_org;
    *my = info[chosen].y_org;
    *mw = info[chosen].width;
    *mh = info[chosen].height;
    XFree(info);
}

static void
draw_centered_text(cairo_t *cr, const char *text, const char *font_desc,
                   double x, double y, double w, double h, Rgb color)
{
    PangoLayout *layout = pango_cairo_create_layout(cr);
    PangoFontDescription *desc = pango_font_description_from_string(font_desc);
    PangoRectangle ink, logical;

    pango_layout_set_font_description(layout, desc);
    pango_layout_set_alignment(layout, PANGO_ALIGN_CENTER);
    pango_layout_set_single_paragraph_mode(layout, TRUE);
    pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
    pango_layout_set_width(layout, (int)(w * PANGO_SCALE));
    pango_layout_set_text(layout, text, -1);
    pango_layout_get_pixel_extents(layout, &ink, &logical);

    cairo_set_source_rgb(cr, color.r, color.g, color.b);
    cairo_move_to(cr, x, y + (h - logical.height) / 2.0 - logical.y);
    pango_cairo_show_layout(cr, layout);

    pango_font_description_free(desc);
    g_object_unref(layout);
}

static void
render_osd(Display *dpy, int screen, Window win, int w, int h,
           const LayoutInfo layouts[MaxGroups], int count, int active)
{
    Rgb bg = parse_hex(DWM_POPUP_BACKGROUND);
    Rgb border = parse_hex(DWM_POPUP_BORDER);
    Rgb accent = parse_hex(DWM_POPUP_ACCENT);
    Rgb accent_ink = parse_hex(DWM_POPUP_ACCENT_INK);
    Rgb fg = parse_hex(DWM_POPUP_FOREGROUND);
    Rgb muted = parse_hex(DWM_POPUP_MUTED);

    Pixmap buf = XCreatePixmap(dpy, win, (unsigned int)w, (unsigned int)h,
                               (unsigned int)DefaultDepth(dpy, screen));
    cairo_surface_t *surface = cairo_xlib_surface_create(
        dpy, buf, DefaultVisual(dpy, screen), w, h);
    cairo_t *cr = cairo_create(surface);

    /* Outer dark container */
    cairo_set_source_rgb(cr, bg.r, bg.g, bg.b);
    cairo_paint(cr);

    /* Subtle rounded border */
    rounded_rect(cr, 1.0, 1.0, w - 2.0, h - 2.0, OuterRadius - 1.0);
    cairo_set_source_rgb(cr, border.r, border.g, border.b);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);

    /* Layout tiles */
    for (int i = 0; i < count; i++) {
        double tx = PadOuter + i * (TileWidth + TileGap);
        double ty = PadOuter;
        int is_active = (i == active);

        if (is_active) {
            rounded_rect(cr, tx, ty, TileWidth, TileHeight, TileRadius);
            cairo_set_source_rgb(cr, accent.r, accent.g, accent.b);
            cairo_fill(cr);
        }

        draw_centered_text(cr, layouts[i].code, "Noto Sans Medium 32",
                           tx + 8.0, ty + 14.0, TileWidth - 16.0, 68.0,
                           is_active ? accent_ink : fg);

        draw_centered_text(cr, layouts[i].label, "Noto Sans 10",
                           tx + 8.0, ty + TileHeight - 32.0, TileWidth - 16.0, 24.0,
                           is_active ? accent_ink : muted);
    }

    cairo_destroy(cr);
    cairo_surface_destroy(surface);

    GC gc = XCreateGC(dpy, win, 0, NULL);
    XCopyArea(dpy, buf, win, gc, 0, 0, (unsigned int)w, (unsigned int)h, 0, 0);
    XFreeGC(dpy, gc);
    XFreePixmap(dpy, buf);
    XFlush(dpy);
}

static Window
create_osd_window(Display *dpy, int screen, int w, int h)
{
    XSetWindowAttributes attrs;
    XClassHint hint = { .res_name = "dwm-xkb-osd", .res_class = "dwm-xkb-osd" };
    Atom type_atom = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
    Atom notif_atom = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_NOTIFICATION", False);

    attrs.override_redirect = True;
    attrs.background_pixel = BlackPixel(dpy, screen);
    attrs.border_pixel = 0;
    attrs.save_under = True;
    attrs.event_mask = ExposureMask;

    Window win = XCreateWindow(
        dpy, RootWindow(dpy, screen), 0, 0, (unsigned int)w, (unsigned int)h, 0,
        CopyFromParent, InputOutput, CopyFromParent,
        CWOverrideRedirect | CWBackPixel | CWBorderPixel | CWSaveUnder | CWEventMask,
        &attrs);

    XSetClassHint(dpy, win, &hint);
    XChangeProperty(dpy, win, type_atom, XA_ATOM, 32, PropModeReplace,
                    (unsigned char *)&notif_atom, 1);
    apply_window_shape(dpy, win, w, h);
    return win;
}

static void
show_osd(Display *dpy, int screen, Window win, Window focus_win, int *cur_w, int *cur_h,
         const LayoutInfo layouts[MaxGroups], int count, int active)
{
    int w = PadOuter * 2 + count * TileWidth + (count - 1) * TileGap;
    int h = PadOuter * 2 + TileHeight;
    int mx, my, mw, mh;

    if (w != *cur_w || h != *cur_h) {
        XResizeWindow(dpy, win, (unsigned int)w, (unsigned int)h);
        apply_window_shape(dpy, win, w, h);
        *cur_w = w;
        *cur_h = h;
    }

    active_monitor_rect(dpy, screen, focus_win, &mx, &my, &mw, &mh);
    XMoveWindow(dpy, win, mx + (mw - w) / 2, my + (mh - h) / 2);
    XMapRaised(dpy, win);
    render_osd(dpy, screen, win, w, h, layouts, count, active);
}

int
main(int argc, char **argv)
{
    int show_once = 0;
    if (argc == 2 && strcmp(argv[1], "--show") == 0) {
        show_once = 1;
    } else if (argc != 1) {
        fprintf(stderr, "Usage: dwm-xkb-osd [--show]\n");
        return 2;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);

    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) {
        fprintf(stderr, "dwm-xkb-osd: cannot open X display\n");
        return 1;
    }

    int xkb_event = 0, xkb_error = 0, major = XkbMajorVersion, minor = XkbMinorVersion;
    if (!XkbQueryExtension(dpy, NULL, &xkb_event, &xkb_error, &major, &minor)) {
        fprintf(stderr, "dwm-xkb-osd: XKB extension is unavailable\n");
        XCloseDisplay(dpy);
        return 1;
    }

    XkbSelectEvents(dpy, XkbUseCoreKbd,
                    XkbStateNotifyMask | XkbNewKeyboardNotifyMask | XkbMapNotifyMask,
                    XkbStateNotifyMask | XkbNewKeyboardNotifyMask | XkbMapNotifyMask);

    int screen = DefaultScreen(dpy);
    Window root = RootWindow(dpy, screen);
    Atom net_active = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
    int per_window = !show_once && per_window_enabled();
    Window current_win = None;
    int suppress_osd_group = -1;

    if (per_window) {
        XSelectInput(dpy, root, PropertyChangeMask | SubstructureNotifyMask);
        current_win = query_active_window(dpy, root, net_active);
    }

    LayoutInfo layouts[MaxGroups];
    int count = load_layouts(dpy, layouts);
    XkbStateRec state;
    int active = 0;
    if (XkbGetState(dpy, XkbUseCoreKbd, &state) == Success)
        active = state.group;
    if (per_window && current_win != None)
        set_window_group(current_win, active);

    int win_w = PadOuter * 2 + count * TileWidth + (count - 1) * TileGap;
    int win_h = PadOuter * 2 + TileHeight;
    Window win = create_osd_window(dpy, screen, win_w, win_h);
    int duration = osd_duration_ms();
    int visible = 0;
    int64_t hide_at = 0;

    if (show_once) {
        show_osd(dpy, screen, win, query_active_window(dpy, root, net_active),
                 &win_w, &win_h, layouts, count, active);
        visible = 1;
        hide_at = now_ms() + duration;
    }

    struct pollfd pfd = { .fd = ConnectionNumber(dpy), .events = POLLIN };

    while (running) {
        while (XPending(dpy) > 0) {
            XEvent ev;
            XNextEvent(dpy, &ev);

            if (ev.type == xkb_event) {
                XkbEvent *xev = (XkbEvent *)&ev;
                if (xev->any.xkb_type == XkbStateNotify &&
                    (xev->state.changed & XkbGroupStateMask)) {
                    int next = xev->state.group;
                    if (next != active) {
                        active = next;
                        if (per_window && current_win != None)
                            set_window_group(current_win, active);
                        if (suppress_osd_group == active) {
                            suppress_osd_group = -1;
                            wake_status_bar();
                        } else {
                            suppress_osd_group = -1;
                            count = load_layouts(dpy, layouts);
                            wake_status_bar();
                            show_osd(dpy, screen, win,
                                     query_active_window(dpy, root, net_active),
                                     &win_w, &win_h, layouts, count, active);
                            visible = 1;
                            hide_at = now_ms() + duration;
                        }
                    } else if (suppress_osd_group == active) {
                        suppress_osd_group = -1;
                    }
                } else if (xev->any.xkb_type == XkbNewKeyboardNotify ||
                           xev->any.xkb_type == XkbMapNotify) {
                    count = load_layouts(dpy, layouts);
                    if (XkbGetState(dpy, XkbUseCoreKbd, &state) == Success)
                        active = state.group;
                    wake_status_bar();
                    if (visible)
                        show_osd(dpy, screen, win,
                                 query_active_window(dpy, root, net_active),
                                 &win_w, &win_h, layouts, count, active);
                }
            } else if (per_window && ev.type == PropertyNotify &&
                       ev.xproperty.window == root &&
                       ev.xproperty.atom == net_active) {
                Window next_win = query_active_window(dpy, root, net_active);
                if (next_win != None && next_win != win && next_win != current_win) {
                    if (current_win != None)
                        set_window_group(current_win, active);
                    current_win = next_win;
                    int target = get_window_group(current_win);
                    if (target >= count)
                        target = 0;
                    if (target != active) {
                        suppress_osd_group = target;
                        XkbLockGroup(dpy, XkbUseCoreKbd, (unsigned int)target);
                        XFlush(dpy);
                    }
                }
            } else if (per_window && ev.type == DestroyNotify) {
                Window destroyed = ev.xdestroywindow.window;
                forget_window(destroyed);
                if (current_win == destroyed)
                    current_win = None;
            } else if (ev.type == Expose && ev.xexpose.window == win &&
                       ev.xexpose.count == 0 && visible) {
                render_osd(dpy, screen, win, win_w, win_h, layouts, count, active);
            }
        }

        int timeout = -1;
        if (visible) {
            int64_t remaining = hide_at - now_ms();
            if (remaining <= 0) {
                XUnmapWindow(dpy, win);
                XFlush(dpy);
                visible = 0;
                if (show_once)
                    break;
                continue;
            }
            timeout = (int)remaining;
        }

        if (poll(&pfd, 1, timeout) < 0 && errno != EINTR)
            break;
    }

    XDestroyWindow(dpy, win);
    XCloseDisplay(dpy);
    return 0;
}
