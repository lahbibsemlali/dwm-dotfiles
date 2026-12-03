#include <stdio.h>
#include <string.h>
#include <X11/XKBlib.h>

int
main(int argc, char **argv)
{
    Display *display;
    XkbStateRec state;
    int group, result;

    if (argc != 2 || (strcmp(argv[1], "us") && strcmp(argv[1], "toggle"))) {
        fprintf(stderr, "Usage: dwm-xkb us|toggle\n");
        return 2;
    }
    display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "dwm-xkb: cannot open X display\n");
        return 1;
    }
    if (XkbGetState(display, XkbUseCoreKbd, &state) != Success) {
        XCloseDisplay(display);
        return 1;
    }
    group = strcmp(argv[1], "toggle") == 0 && state.group == 0 ? 1 : 0;
    result = XkbLockGroup(display, XkbUseCoreKbd, group);
    XCloseDisplay(display);
    return result ? 0 : 1;
}
