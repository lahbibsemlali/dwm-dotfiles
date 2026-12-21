#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <X11/Xatom.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XTest.h>

static Display *display;
static Window root;
enum { Shift = 1, Control = 2 };

static void
pause_for_wm(void)
{
    nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
}

static void
set_title(Window win, const char *title)
{
    XChangeProperty(display, win, XInternAtom(display, "_NET_WM_NAME", False),
                    XInternAtom(display, "UTF8_STRING", False), 8, PropModeReplace,
                    (const unsigned char *)title, strlen(title));
    XFlush(display);
}

static Window
open_window(void)
{
    Window win = XCreateSimpleWindow(display, root, 200, 100, 120, 90, 0, 0, 0);
    set_title(win, "Nested window · العربية 😀");
    XMapWindow(display, win);
    XFlush(display);
    return win;
}

static void
key(KeySym symbol, unsigned int modifiers)
{
    KeyCode super_key = XKeysymToKeycode(display, XK_Super_L);
    KeyCode shift_key = XKeysymToKeycode(display, XK_Shift_L);
    KeyCode control_key = XKeysymToKeycode(display, XK_Control_L);
    KeyCode keycode = XKeysymToKeycode(display, symbol);

    XTestFakeKeyEvent(display, super_key, True, CurrentTime);
    if (modifiers & Shift)
        XTestFakeKeyEvent(display, shift_key, True, CurrentTime);
    if (modifiers & Control)
        XTestFakeKeyEvent(display, control_key, True, CurrentTime);
    XTestFakeKeyEvent(display, keycode, True, CurrentTime);
    XTestFakeKeyEvent(display, keycode, False, CurrentTime);
    if (modifiers & Control)
        XTestFakeKeyEvent(display, control_key, False, CurrentTime);
    if (modifiers & Shift)
        XTestFakeKeyEvent(display, shift_key, False, CurrentTime);
    XTestFakeKeyEvent(display, super_key, False, CurrentTime);
    XFlush(display);
}

static void
expect_x(Window win, int expected)
{
    XWindowAttributes attributes;

    for (int attempt = 0; attempt < 150; attempt++) {
        assert(XGetWindowAttributes(display, win, &attributes));
        if (attributes.map_state == IsViewable &&
            (expected < 0 ? attributes.x < 0 : attributes.x == expected))
            return;
        pause_for_wm();
    }
    fprintf(stderr, "Window x=%d, expected %d\n", attributes.x, expected);
    exit(1);
}

static Window
find_override_window(const char *res_class)
{
    Window parent, root_return, found = None, *children = NULL;
    unsigned int count;

    assert(XQueryTree(display, root, &root_return, &parent, &children, &count));
    for (unsigned int i = 0; i < count && !found; i++) {
        XClassHint hint;
        XWindowAttributes attributes;
        if (XGetWindowAttributes(display, children[i], &attributes) && attributes.override_redirect &&
            XGetClassHint(display, children[i], &hint)) {
            if (strcmp(hint.res_class, res_class) == 0)
                found = children[i];
            XFree(hint.res_name);
            XFree(hint.res_class);
        }
    }
    XFree(children);
    return found;
}

static Window
find_bar(void)
{
    Window bar = find_override_window("dwm");
    assert(bar != None);
    return bar;
}

static uint64_t
bar_image(Window bar)
{
    XWindowAttributes attributes;
    uint64_t hash = 0;
    XImage *image;

    assert(XGetWindowAttributes(display, bar, &attributes));
    image = XGetImage(display, bar, 0, 0, attributes.width, attributes.height, AllPlanes, ZPixmap);
    assert(image);
    for (int y = 0; y < image->height; y++)
        for (int x = 0; x < image->width; x++)
            hash = (hash ^ XGetPixel(image, x, y)) * UINT64_C(1099511628211);
    XDestroyImage(image);
    return hash;
}

static uint64_t
visible_title(Window client, Window bar, const char *title, uint64_t previous)
{
    set_title(client, title);
    for (int attempt = 0; attempt < 150; attempt++) {
        uint64_t hash = bar_image(bar);
        if (hash != previous)
            return hash;
        pause_for_wm();
    }
    fprintf(stderr, "Panel did not redraw the changed title\n");
    exit(1);
}

static void
test_arabic_title(void)
{
    Window client = open_window(), bar = find_bar();
    uint64_t initial, logical, unrelated, shaped;

    expect_x(client, 6);
    initial = bar_image(bar);
    logical = visible_title(client, bar, "ببب", initial);
    unrelated = visible_title(client, bar, "مرحبا", logical);
    /* Same connected initial, medial and final forms in logical order. */
    shaped = visible_title(client, bar, "ﺑﺒﺐ", unrelated);
    if (logical != shaped) {
        fprintf(stderr, "Arabic title did not render the joined letterforms\n");
        exit(1);
    }
}

static void
set_gap(int gap)
{
    char path[4096];
    FILE *file;
    assert(snprintf(path, sizeof path, "%s/.Xresources", getenv("HOME")) < (int)sizeof path);
    assert((file = fopen(path, "w")));
    fprintf(file, "dwm.gaps: %d\n", gap);
    assert(fclose(file) == 0);
}

static void
test_restart(void)
{
    Window first = open_window(), second;
    expect_x(first, 6);
    key(XK_2, Shift);
    key(XK_1, 0);
    expect_x(first, -1);
    second = open_window();
    expect_x(second, 6);
    set_gap(19);
    key(XK_r, Shift);
    expect_x(second, 19);
    expect_x(first, -1);
    key(XK_2, 0);
    expect_x(first, 19);
    expect_x(second, -1);
    set_gap(14);
    key(XK_r, Shift);
    expect_x(first, 14);
    expect_x(second, -1);
}

static void
test_pertag(void)
{
    Window first = open_window(), second, scratch;
    expect_x(first, 6);
    key(XK_f, 0);
    expect_x(first, 0);
    key(XK_2, 0);
    expect_x(first, -1);
    second = open_window();
    expect_x(second, 6);
    key(XK_1, 0);
    expect_x(first, 0);
    key(XK_2, 0);
    expect_x(second, 6);
    key(XK_1, Control);
    key(XK_f, 0);
    expect_x(first, 0);
    expect_x(second, 0);
    key(XK_1, Control);
    expect_x(first, -1);
    expect_x(second, 6);
    set_gap(14);
    key(XK_r, Shift);
    expect_x(second, 14);
    key(XK_1, 0);
    expect_x(first, 0);
    key(XK_s, 0);
    expect_x(first, -1);
    scratch = open_window();
    expect_x(scratch, 14);
    key(XK_s, 0);
    expect_x(first, 0);
    expect_x(scratch, -1);
}

static void
test_appearance(int x, int min_y, int max_y, const char *border)
{
    XWindowAttributes attributes;
    XColor color, exact;
    XImage *image;
    unsigned long pixel;
    Window window = open_window();

    expect_x(window, x);
    assert(XGetWindowAttributes(display, window, &attributes));
    if (attributes.y < min_y || attributes.y > max_y) {
        fprintf(stderr, "Window y=%d, expected %d–%d\n", attributes.y, min_y, max_y);
        exit(1);
    }
    assert(XAllocNamedColor(display, DefaultColormap(display, DefaultScreen(display)), border, &color, &exact));
    image = XGetImage(display, root, attributes.x, attributes.y, 1, 1, AllPlanes, ZPixmap);
    assert(image);
    pixel = XGetPixel(image, 0, 0);
    XDestroyImage(image);
    assert(pixel == color.pixel);
}

static void
expect_xkb_group(int expected)
{
    XkbStateRec state;

    for (int attempt = 0; attempt < 150; attempt++) {
        assert(XkbGetState(display, XkbUseCoreKbd, &state) == Success);
        if (state.group == expected)
            return;
        pause_for_wm();
    }
    fprintf(stderr, "XKB group=%d, expected %d\n", state.group, expected);
    exit(1);
}

static void
test_xkb_osd(void)
{
    Window first = open_window(), second, osd = None;
    XWindowAttributes attrs;
    int screen_w = DisplayWidth(display, DefaultScreen(display));
    int screen_h = DisplayHeight(display, DefaultScreen(display));

    expect_x(first, 6);
    for (int attempt = 0; attempt < 150; attempt++) {
        osd = find_override_window("dwm-xkb-osd");
        if (osd != None)
            break;
        pause_for_wm();
    }
    assert(osd != None);
    assert(XGetWindowAttributes(display, osd, &attrs));
    assert(attrs.map_state == IsUnmapped);

    assert(system("dwm-xkb toggle") == 0);
    for (int attempt = 0; attempt < 150; attempt++) {
        assert(XGetWindowAttributes(display, osd, &attrs));
        if (attrs.map_state == IsViewable)
            break;
        pause_for_wm();
    }
    assert(attrs.map_state == IsViewable);
    int cx = attrs.x + attrs.width / 2;
    int cy = attrs.y + attrs.height / 2;
    assert(cx >= screen_w / 2 - 2 && cx <= screen_w / 2 + 2);
    assert(cy >= screen_h / 2 - 2 && cy <= screen_h / 2 + 2);

    for (int attempt = 0; attempt < 150; attempt++) {
        assert(XGetWindowAttributes(display, osd, &attrs));
        if (attrs.map_state == IsUnmapped)
            break;
        pause_for_wm();
    }
    assert(attrs.map_state == IsUnmapped);

    /* Opening a second window should silently restore group 0 (EN) without showing the OSD. */
    second = open_window();
    expect_x(second, 6);
    expect_xkb_group(0);
    assert(system("test \"$(dwm-xkb get)\" = EN") == 0);
    assert(XGetWindowAttributes(display, osd, &attrs));
    assert(attrs.map_state == IsUnmapped);

    /* Focusing back to the first window should silently restore group 1 (AR). */
    key(XK_j, 0);
    expect_xkb_group(1);
    assert(system("test \"$(dwm-xkb get)\" = AR") == 0);
    assert(XGetWindowAttributes(display, osd, &attrs));
    assert(attrs.map_state == IsUnmapped);
}

static void
test_fakefullscreen(void)
{
    Window first = open_window(), second = open_window();
    XWindowAttributes before, after;
    Atom wm_state = XInternAtom(display, "_NET_WM_STATE", False);
    Atom wm_fs = XInternAtom(display, "_NET_WM_STATE_FULLSCREEN", False);
    XEvent ev = {0};

    expect_x(second, 6);
    assert(XGetWindowAttributes(display, second, &before));

    ev.xclient.type = ClientMessage;
    ev.xclient.window = second;
    ev.xclient.message_type = wm_state;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = 1; /* _NET_WM_STATE_ADD */
    ev.xclient.data.l[1] = (long)wm_fs;
    XSendEvent(display, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
    XFlush(display);

    /* Wait for _NET_WM_STATE_FULLSCREEN property while staying in its tile. */
    int has_fs = 0;
    for (int attempt = 0; attempt < 150 && !has_fs; attempt++) {
        Atom actual_type = None;
        int actual_format = 0;
        unsigned long count = 0, remaining = 0;
        unsigned char *data = NULL;
        if (XGetWindowProperty(display, second, wm_state, 0, 4, False, XA_ATOM,
                               &actual_type, &actual_format, &count, &remaining,
                               &data) == Success && data) {
            for (unsigned long i = 0; i < count; i++)
                if (((Atom *)data)[i] == wm_fs)
                    has_fs = 1;
            XFree(data);
        }
        if (!has_fs)
            pause_for_wm();
    }
    assert(has_fs);
    assert(XGetWindowAttributes(display, second, &after));
    assert(after.x == before.x && after.y == before.y &&
           after.width == before.width && after.height == before.height);

    /* Super+Shift+F still upgrades cleanly to real fullscreen covering the screen. */
    key(XK_f, Shift);
    for (int attempt = 0; attempt < 150; attempt++) {
        assert(XGetWindowAttributes(display, second, &after));
        if (after.x == 0 && after.y == 0 &&
            after.width == DisplayWidth(display, DefaultScreen(display)))
            break;
        pause_for_wm();
    }
    assert(after.x == 0 && after.y == 0);
    assert(after.width == DisplayWidth(display, DefaultScreen(display)));
    (void)first;
}

static void
test_swallow(void)
{
    Window term = XCreateSimpleWindow(display, root, 200, 100, 120, 90, 0, 0, 0);
    XClassHint hint = { .res_name = "kitty", .res_class = "kitty" };
    XWindowAttributes attrs;
    pid_t child;

    XSetClassHint(display, term, &hint);
    set_title(term, "kitty");
    XMapWindow(display, term);
    XFlush(display);
    expect_x(term, 6);

    child = fork();
    assert(child >= 0);
    if (child == 0) {
        Display *cdpy = XOpenDisplay(NULL);
        Window croot, cwin;
        XClassHint chint = { .res_name = "mpv", .res_class = "mpv" };
        if (!cdpy)
            _exit(1);
        croot = DefaultRootWindow(cdpy);
        cwin = XCreateSimpleWindow(cdpy, croot, 200, 100, 120, 90, 0, 0, 0);
        XSetClassHint(cdpy, cwin, &chint);
        XMapWindow(cdpy, cwin);
        XFlush(cdpy);
        pause();
        XCloseDisplay(cdpy);
        _exit(0);
    }

    /* Terminal window should be unmapped (swallowed) once the child GUI window maps. */
    for (int attempt = 0; attempt < 150; attempt++) {
        assert(XGetWindowAttributes(display, term, &attrs));
        if (attrs.map_state == IsUnmapped)
            break;
        pause_for_wm();
    }
    assert(attrs.map_state == IsUnmapped);

    /* Killing the child GUI app should unswallow and restore the terminal cleanly. */
    kill(child, SIGTERM);
    waitpid(child, NULL, 0);
    for (int attempt = 0; attempt < 150; attempt++) {
        assert(XGetWindowAttributes(display, term, &attrs));
        if (attrs.map_state == IsViewable && attrs.x == 6)
            return;
        pause_for_wm();
    }
    fprintf(stderr, "Terminal did not unswallow after child exited\n");
    exit(1);
}

static void
expect_pointer_near(int tx, int ty)
{
    Window r, c;
    int rx = 0, ry = 0, wx = 0, wy = 0;
    unsigned int mask = 0;

    for (int attempt = 0; attempt < 150; attempt++) {
        assert(XQueryPointer(display, root, &r, &c, &rx, &ry, &wx, &wy, &mask));
        if (abs(rx - tx) <= 4 && abs(ry - ty) <= 4)
            return;
        pause_for_wm();
    }
    fprintf(stderr, "Pointer at (%d,%d), expected near (%d,%d)\n", rx, ry, tx, ty);
    exit(1);
}

static void
test_warp(void)
{
    Window win = open_window();
    XWindowAttributes attrs;

    expect_x(win, 6);
    key(XK_2, Shift);
    key(XK_1, 0);
    expect_x(win, -1);

    XWarpPointer(display, None, root, 0, 0, 0, 0, 10, 10);
    XFlush(display);
    key(XK_2, 0);
    expect_x(win, 6);
    assert(XGetWindowAttributes(display, win, &attrs));
    expect_pointer_near(attrs.x + attrs.width / 2, attrs.y + attrs.height / 2);

    /* Pressing Super+2 again when already on tag 2 still summons the cursor there. */
    XWarpPointer(display, None, root, 0, 0, 0, 0, 10, 10);
    XFlush(display);
    key(XK_2, 0);
    expect_pointer_near(attrs.x + attrs.width / 2, attrs.y + attrs.height / 2);
}

int
main(int argc, char **argv)
{
    assert((display = XOpenDisplay(NULL)));
    root = DefaultRootWindow(display);
    if (argc == 3 && strcmp(argv[1], "gaps") == 0)
        expect_x(open_window(), atoi(argv[2]));
    else if (argc == 6 && strcmp(argv[1], "appearance") == 0)
        test_appearance(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), argv[5]);
    else if (argc == 2 && strcmp(argv[1], "restart") == 0)
        test_restart();
    else if (argc == 2 && strcmp(argv[1], "pertag") == 0)
        test_pertag();
    else if (argc == 2 && strcmp(argv[1], "arabic-title") == 0)
        test_arabic_title();
    else if (argc == 2 && strcmp(argv[1], "xkb-osd") == 0)
        test_xkb_osd();
    else if (argc == 2 && strcmp(argv[1], "fakefullscreen") == 0)
        test_fakefullscreen();
    else if (argc == 2 && strcmp(argv[1], "swallow") == 0)
        test_swallow();
    else if (argc == 2 && strcmp(argv[1], "warp") == 0)
        test_warp();
    else
        return 2;
    XCloseDisplay(display);
    return 0;
}
