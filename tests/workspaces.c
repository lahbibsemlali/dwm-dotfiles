#include <assert.h>

#define main dwm_main
#include "dwm.c"
#undef main

static int screens = 1;

Bool
__wrap_XineramaIsActive(Display *display)
{
    (void)display;
    return True;
}

XineramaScreenInfo *
__wrap_XineramaQueryScreens(Display *display, int *count)
{
    XineramaScreenInfo *info = calloc(screens, sizeof(*info));
    (void)display;
    assert(info);
    *count = screens;
    info[0] = (XineramaScreenInfo){0, 0, 0, 1920, 1080};
    if (screens > 1)
        info[1] = (XineramaScreenInfo){1, 1920, 0, 2560, 1440};
    if (screens > 2)
        info[2] = (XineramaScreenInfo){2, 4480, 0, 1280, 1024};
    return info;
}

Bool
__wrap_XQueryPointer(Display *display, Window window, Window *root_return, Window *child_return,
                     int *root_x, int *root_y, int *win_x, int *win_y, unsigned int *mask)
{
    (void)display; (void)window; (void)root_return; (void)child_return;
    (void)root_x; (void)root_y; (void)win_x; (void)win_y; (void)mask;
    return False;
}

int
__wrap_XUnmapWindow(Display *display, Window window)
{
    (void)display; (void)window;
    return 0;
}

int
__wrap_XDestroyWindow(Display *display, Window window)
{
    (void)display; (void)window;
    return 0;
}

int
main(void)
{
    Monitor *dell;
    Client terminal = {.tags = 1U}, browser = {.tags = 2U};
    Client external = {.tags = 4U};

    screens = 2;
    assert(updategeom());
    assert(mons->tagset[0] == 1U);
    assert(mons->next->assignedtag == 4U); /* Dell already connected at login */
    screens = 1;
    updategeom();

    terminal.mon = browser.mon = mons;
    terminal.next = &browser;
    mons->clients = &terminal;
    screens = 2;
    assert(updategeom());
    dell = mons->next;
    assert(dell->tagset[0] == 4U && dell->tagset[1] == 4U);
    assert(dell->mw == 2560 && dell->mh == 1440);
    assert(bartags(dell) == 4U && !(bartags(mons) & 4U));
    assert(workspaceowner(mons, 4U) == dell);
    assert(workspaceowner(dell, 1U) == mons && workspaceowner(dell, 2U) == mons);
    assert(workspaceowner(dell, SCRATCHTAG) == dell);

    external.mon = dell;
    dell->clients = dell->stack = &external;
    screens = 1;
    assert(updategeom());
    assert(external.mon == mons && external.tags == 4U && (bartags(mons) & 4U));
    assert(terminal.mon == mons && terminal.tags == 1U);
    assert(browser.mon == mons && browser.tags == 2U);

    screens = 3;
    assert(updategeom());
    assert(mons->next->assignedtag == 8U);
    assert(mons->next->next->assignedtag == 16U);
    assert(workspaceowner(mons, 4U) == mons);
    external.tags = TAGMASK;
    assert(freeworkspacetag() == 0U);

    cleanupmon(mons->next->next);
    cleanupmon(mons->next);
    cleanupmon(mons);
    return 0;
}
