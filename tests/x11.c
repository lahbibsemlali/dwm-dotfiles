#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <X11/Xlib.h>

static Display *display;
static Window root;

static void
pause_for_wm(void)
{
    nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
}

static Window
open_window(void)
{
    Window win = XCreateSimpleWindow(display, root, 200, 100, 120, 90, 0, 0, 0);
    XStoreName(display, win, "Nested window 😀");
    XMapWindow(display, win);
    XFlush(display);
    return win;
}

static void
expect_x(Window win, int expected)
{
    XWindowAttributes attributes;

    for (int attempt = 0; attempt < 150; attempt++) {
        assert(XGetWindowAttributes(display, win, &attributes));
        if (attributes.map_state == IsViewable && attributes.x == expected)
            return;
        pause_for_wm();
    }
    fprintf(stderr, "Window x=%d, expected %d\n", attributes.x, expected);
    exit(1);
}

int
main(int argc, char **argv)
{
    assert(argc == 3 && strcmp(argv[1], "gaps") == 0);
    assert((display = XOpenDisplay(NULL)));
    root = DefaultRootWindow(display);
    expect_x(open_window(), atoi(argv[2]));
    XCloseDisplay(display);
    return 0;
}
