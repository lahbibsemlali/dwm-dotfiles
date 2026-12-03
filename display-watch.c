#include <stdio.h>
#include <stdlib.h>
#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>

int
main(void)
{
    Display *display = XOpenDisplay(NULL);
    int event_base, error_base;
    int major, minor;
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
    XSync(display, False);
    (void)system("dwm-displays --hotplug");

    for (;;) {
        XNextEvent(display, &event);
        if (event.type == event_base + RRNotify &&
            ((XRRNotifyEvent *)&event)->subtype == RRNotify_OutputChange) {
            while (XCheckTypedEvent(display, event_base + RRNotify, &event))
                ;
            (void)system("dwm-displays --hotplug");
        }
    }
}
