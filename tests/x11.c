#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <X11/Xatom.h>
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

static Window
open_window(void)
{
    const char title[] = "Nested window · العربية 😀";
    Window win = XCreateSimpleWindow(display, root, 200, 100, 120, 90, 0, 0, 0);
    XChangeProperty(display, win, XInternAtom(display, "_NET_WM_NAME", False),
                    XInternAtom(display, "UTF8_STRING", False), 8, PropModeReplace,
                    (const unsigned char *)title, sizeof title - 1);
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
    else
        return 2;
    XCloseDisplay(display);
    return 0;
}
