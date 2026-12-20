#include <assert.h>

#define main dwm_main
#include "dwm.c"
#undef main

static int screens = 1;

unsigned int
__wrap_drw_fontset_getwidth(Drw *drawing, const char *label)
{
    unsigned int width = 0;

    (void)drawing;
    for (; *label; label++)
        if (((unsigned char)*label & 0xc0) != 0x80)
            width += 8;
    return width;
}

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

XWMHints *
__wrap_XGetWMHints(Display *display, Window window)
{
    (void)display; (void)window;
    return NULL;
}

static void
checkpanel(Monitor *m, unsigned int tags, int expect_battery, int expect_brightness,
           int expect_layout, int expect_mic, int expect_dnd, int expect_caffeine, int expect_mits)
{
    BarItem items[BarCapacity];
    unsigned int seen = 0;
    int clock = 0, battery = 0, brightness = 0, layout = 0, mic = 0, dnd = 0, caffeine = 0, mits = 0;
    int volume = 0, power = 0;
    size_t count = layoutbar(m, items);

    assert(count <= BarCapacity);
    for (size_t i = 0; i < count; i++) {
        BarItem *item = &items[i];
        Arg arg;

        assert(item->x >= 0 && item->x + item->width <= m->ww);
        assert(barclick(m, item->x + item->width / 2, &arg) == item->click);
        assert(arg.ui == item->tag);
        for (size_t j = 0; j < i; j++)
            assert(item->x >= items[j].x + items[j].width ||
                   items[j].x >= item->x + item->width);
        if (item->click == ClkTagBar)
            seen |= arg.ui;
        if (strcmp(item->label, "󰥔  Thu 03 Dec  11:07") == 0) {
            assert(item->x == (m->ww - item->width) / 2);
            assert(item->colors == SchemeBarClock && item->group == BarSingle);
            clock++;
        }
        if (item->click == ClkStatusText && strstr(item->label, "91%"))
            battery++;
        if (item->click == ClkStatusText && strstr(item->label, "30%"))
            brightness++;
        if (item->click == ClkPanelLayout && strstr(item->label, "AR")) {
            assert(item->group == BarControls);
            layout++;
        }
        if (item->click == ClkPanelMic) {
            assert(item->group == BarControls && item->colors == SchemePanelUrgent);
            mic++;
        }
        if (item->click == ClkPanelDnd) {
            assert(item->group == BarControls && item->colors == SchemeBarClock);
            dnd++;
        }
        if (item->click == ClkPanelCaffeine) {
            assert(item->group == BarControls && item->colors == SchemeBarClock);
            caffeine++;
        }
        if (item->click == ClkPanelMits && strstr(item->label, "1/3")) {
            assert(item->group == BarControls);
            mits++;
        }
        if (item->click == ClkPanelVolume && strstr(item->label, "65%"))
            volume++;
        if (item->click == ClkPanelPower) {
            assert(item->group == BarControls);
            power++;
        }
    }
    assert(seen == tags && clock == 1 && battery == expect_battery && volume == 1 && power == 1);
    assert(brightness == expect_brightness && layout == expect_layout);
    assert(mic == expect_mic && dnd == expect_dnd && caffeine == expect_caffeine && mits == expect_mits);
}

int
main(void)
{
    Monitor *dell;
    Client terminal = {.tags = 1U}, browser = {.tags = 2U, .win = 12};
    Client external = {.tags = 4U};
    XEvent activation = {0};

    screens = 2;
    assert(updategeom());
    assert(mons->tagset[0] == 1U);
    assert(mons->next->assignedtag == 4U); /* Dell already connected at login */
    screens = 1;
    updategeom();

    terminal.mon = browser.mon = mons;
    terminal.next = &browser;
    mons->clients = &terminal;
    assert(windowviewtag(&terminal) == 0 && windowviewtag(&browser) == 2U);
    browser.tags |= 8U;
    assert(windowviewtag(&browser) == 2U);
    browser.tags = 2U;
    netatom[NetActiveWindow] = 112;
    activation.xclient.window = browser.win;
    activation.xclient.message_type = netatom[NetActiveWindow];
    activation.xclient.format = 32;
    activation.xclient.data.l[0] = 1; /* Ordinary application request */
    clientmessage(&activation);
    assert(browser.isurgent && selmon == mons && mons->tagset[0] == 1U);
    screens = 2;
    assert(updategeom());
    dell = mons->next;
    assert(dell->tagset[0] == 4U && dell->tagset[1] == 4U);
    assert(dell->mw == 2560 && dell->mh == 1440);
    assert(bartags(dell) == 4U && !(bartags(mons) & 4U));
    assert(workspaceowner(mons, 4U) == dell);
    assert(workspaceowner(dell, 1U) == mons && workspaceowner(dell, 2U) == mons);
    assert(workspaceowner(dell, SCRATCHTAG) == dell);
    lrpad = 16;
    strcpy(stext, "Wi-Fi|VOL 65%|AC 91%|Thu 03 Dec  11:07|30%|AR|MIC,DND,CAF|1/3");
    checkpanel(mons, TAGMASK & ~4U, 1, 1, 1, 1, 1, 1, 1);
    checkpanel(dell, 4U, 1, 1, 1, 1, 1, 1, 1);
    strcpy(stext, "LAN|VOL 65%||Thu 03 Dec  11:07");
    checkpanel(dell, 4U, 0, 0, 0, 0, 0, 0, 0);

    external.mon = dell;
    assert(windowviewtag(&external) == 0);
    dell->tagset[dell->seltags] = SCRATCHTAG;
    assert(windowviewtag(&external) == 4U);
    dell->tagset[dell->seltags] = 4U;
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
