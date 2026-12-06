#include <stdio.h>
#include <stdlib.h>
#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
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

int
main(void)
{
    Display *display = XOpenDisplay(NULL);
    const char *touchpad = getenv("DWM_TOUCHPAD");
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
    if (touchpad && *touchpad) {
        input_opcode = watch_input(display);
        if (input_opcode < 0)
            fprintf(stderr, "dwm-display-watch: XInput2 device events are unavailable\n");
    }
    XSync(display, False);
    if (touchpad && *touchpad)
        configure_touchpad();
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
            if (flags & (XISlaveAdded | XIDeviceEnabled))
                configure_touchpad();
        }
    }
}
