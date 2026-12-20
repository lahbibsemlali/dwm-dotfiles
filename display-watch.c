#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
#include <X11/extensions/XKBrules.h>
#include <X11/extensions/Xrandr.h>

static int
watch_input(Display *display)
{
    int opcode, event_base, error_base;
    int major = 2, minor = 0;
    unsigned char bits[XIMaskLen(XI_HierarchyChanged)] = {0};
    XIEventMask mask = {XIAllDevices, sizeof bits, bits};

    if (!XQueryExtension(display, "XInputExtension", &opcode, &event_base, &error_base) ||
        XIQueryVersion(display, &major, &minor) != Success || major < 2)
        return -1;
    XISetMask(bits, XI_HierarchyChanged);
    if (XISelectEvents(display, DefaultRootWindow(display), &mask, 1) != Success)
        return -1;
    return opcode;
}

static void
configure_touchpad(void)
{
    const char *scroll = getenv("DWM_NATURAL_SCROLL");

    if (system("xinput set-prop \"$DWM_TOUCHPAD\" 'libinput Tapping Enabled' 1") != 0)
        fprintf(stderr, "dwm-display-watch: could not enable tap-to-click on %s\n",
                getenv("DWM_TOUCHPAD"));
    if (scroll && (scroll[0] == '0' || scroll[0] == '1') && scroll[1] == '\0' &&
        system("xinput set-prop \"$DWM_TOUCHPAD\" 'libinput Natural Scrolling Enabled' \"$DWM_NATURAL_SCROLL\"") != 0)
        fprintf(stderr, "dwm-display-watch: could not set natural scrolling on %s\n",
                getenv("DWM_TOUCHPAD"));
}

static int
valid_xkb_layout(const char *layout)
{
    if (!layout || !*layout)
        return 0;
    for (const char *p = layout; *p; p++)
        if (!isalnum((unsigned char)*p) && *p != ',' && *p != '_' && *p != '-')
            return 0;
    return 1;
}

static int
keyboard_matches(Display *display, const char *expected, int multi)
{
    XkbRF_VarDefsRec vd = {0};
    int matches = 0;

    if (!XkbRF_GetNamesProp(display, NULL, &vd))
        return 0;
    if (vd.layout && strcmp(vd.layout, expected) == 0 &&
        (!multi || (vd.options && strstr(vd.options, "grp:alt_shift_toggle"))))
        matches = 1;
    free(vd.model);
    free(vd.layout);
    free(vd.variant);
    free(vd.options);
    return matches;
}

static void
configure_keyboard(Display *display, const char *layout)
{
    int multi;
    pid_t pid;

    if (!valid_xkb_layout(layout))
        return;
    multi = strchr(layout, ',') != NULL;
    if (keyboard_matches(display, layout, multi))
        return;

    pid = fork();
    if (pid == 0) {
        char *args[8];
        int i = 0;

        args[i++] = "setxkbmap";
        args[i++] = "-layout";
        args[i++] = (char *)layout;
        args[i++] = "-option";
        args[i++] = "";
        if (multi) {
            args[i++] = "-option";
            args[i++] = "grp:alt_shift_toggle";
        }
        args[i] = NULL;
        execvp("setxkbmap", args);
        _exit(127);
    }
    if (pid > 0) {
        int status = 0;
        if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
            fprintf(stderr, "dwm-display-watch: could not reapply keyboard layout %s\n", layout);
    }
}

int
main(void)
{
    Display *display = XOpenDisplay(NULL);
    const char *touchpad = getenv("DWM_TOUCHPAD");
    const char *xkb_layout = getenv("DWM_XKB_LAYOUT");
    int event_base, error_base;
    int major, minor;
    int input_opcode = -1;
    XEvent event;

    if (!display) {
        fprintf(stderr, "dwm-display-watch: cannot open X display\n");
        return 1;
    }
    if (!XRRQueryExtension(display, &event_base, &error_base) ||
        !XRRQueryVersion(display, &major, &minor) ||
        major < 1 || (major == 1 && minor < 2)) {
        fprintf(stderr, "dwm-display-watch: RandR 1.2 is required\n");
        XCloseDisplay(display);
        return 1;
    }

    XRRSelectInput(display, DefaultRootWindow(display), RROutputChangeNotifyMask);
    if ((touchpad && *touchpad) || valid_xkb_layout(xkb_layout)) {
        input_opcode = watch_input(display);
        if (input_opcode < 0)
            fprintf(stderr, "dwm-display-watch: XInput2 device events are unavailable\n");
    }
    XSync(display, False);
    if (touchpad && *touchpad)
        configure_touchpad();
    if (valid_xkb_layout(xkb_layout))
        configure_keyboard(display, xkb_layout);
    (void)system("dwm-displays --hotplug");

    for (;;) {
        XNextEvent(display, &event);
        if (event.type == event_base + RRNotify &&
            ((XRRNotifyEvent *)&event)->subtype == RRNotify_OutputChange) {
            while (XCheckTypedEvent(display, event_base + RRNotify, &event))
                ;
            (void)system("dwm-displays --hotplug");
        } else if (event.type == GenericEvent && event.xcookie.extension == input_opcode &&
                   event.xcookie.evtype == XI_HierarchyChanged &&
                   XGetEventData(display, &event.xcookie)) {
            int flags = ((XIHierarchyEvent *)event.xcookie.data)->flags;

            XFreeEventData(display, &event.xcookie);
            if (flags & (XISlaveAdded | XIDeviceEnabled)) {
                if (touchpad && *touchpad)
                    configure_touchpad();
                if (valid_xkb_layout(xkb_layout))
                    configure_keyboard(display, xkb_layout);
            }
        }
    }
}
