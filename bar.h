/* Native X11 panel. Drawing and button hit testing share the same geometry. */
enum { BarEdge = 8, BarGap = 8, BarPad = 4, BarInset = 5, BarCapacity = LENGTH(tags) + 10 };
enum { BarSingle, BarWorkspaces, BarControls, BarGroupCount };

typedef struct {
    int x, width, colors, group;
    unsigned int click, tag;
    char label[256];
} BarItem;

static void
addbaritem(BarItem **end, int x, int width, int colors, int group, unsigned int click,
           unsigned int tag, const char *label)
{
    BarItem *item = (*end)++;

    item->x = x;
    item->width = width;
    item->colors = colors;
    item->group = group;
    item->click = click;
    item->tag = tag;
    snprintf(item->label, sizeof item->label, "%s", label);
}

static void
rightbaritem(BarItem **end, int *right, int left, unsigned int click, const char *label)
{
    int width = TEXTW(label);

    if (*right - width < left + BarGap)
        return;
    *right -= width;
    addbaritem(end, *right, width, SchemePanel, BarControls, click, 0, label);
    *right -= 2;
}

static size_t
layoutbar(Monitor *m, BarItem items[BarCapacity])
{
    BarItem *end = items;
    unsigned int i, visible = m->tagset[m->seltags], shown = bartags(m), occupied = 0, urgent = 0;
    int left = BarEdge + BarPad, right = m->ww - BarEdge - BarPad;
    int width, clockx, titleend;
    char status[sizeof stext], label[64];
    char clocklabel[sizeof stext + 8];
    char *values[] = { "", "", "", "--:--", "" };
    char *field, *separator;
    Client *c;

    for (c = m->clients; c; c = c->next) {
        occupied |= c->tags;
        if (c->isurgent)
            urgent |= c->tags;
    }

    width = TEXTW("󰒓");
    if (left + width <= right) {
        addbaritem(&end, left, width, SchemeBarClock, BarWorkspaces, ClkStatusText, 0, "󰒓");
        left += width + 2;
    }
    for (i = 0; i < LENGTH(tags); i++) {
        if (!(shown & (1U << i)))
            continue;
        width = TEXTW(tags[i]);
        if (left + width > right)
            break;
        addbaritem(&end, left, width,
                   urgent & (1U << i) ? SchemePanelUrgent :
                   visible & (1U << i) ? SchemeBarActive :
                   occupied & (1U << i) ? SchemePanel : SchemePanelIdle,
                   BarWorkspaces, ClkTagBar, 1U << i, tags[i]);
        left += width + 2;
    }
    left += BarGap;
    width = TEXTW(m->ltsymbol);
    if (left + width <= right) {
        addbaritem(&end, left, width, SchemeBar, BarSingle, ClkLtSymbol, 0, m->ltsymbol);
        left += width + BarGap;
    }

    memcpy(status, stext, sizeof status);
    field = status;
    for (i = 0; i < LENGTH(values); i++) {
        separator = strchr(field, '|');
        if (separator)
            *separator = '\0';
        if (*field)
            values[i] = field;
        if (!separator)
            break;
        field = separator + 1;
    }

    rightbaritem(&end, &right, left, ClkPanelPower, "󰐥");
    if (strncmp(values[1], "VOL ", 4) == 0)
        snprintf(label, sizeof label, "󰕾  %.12s", values[1] + 4);
    else
        snprintf(label, sizeof label, "%s", strcmp(values[1], "Mute") == 0 ? "󰝟" : "󰕾");
    rightbaritem(&end, &right, left, ClkPanelVolume, label);
    snprintf(label, sizeof label, "%s", strcmp(values[0], "Wi-Fi") == 0 ? "󰤨" :
             strcmp(values[0], "LAN") == 0 ? "󰈀" : "󰤭");
    rightbaritem(&end, &right, left, ClkPanelNetwork, label);
    rightbaritem(&end, &right, left, ClkPanelBluetooth, "󰂯");
    if (strncmp(values[2], "BAT ", 4) == 0 || strncmp(values[2], "AC ", 3) == 0) {
        int charging = values[2][0] == 'A';
        snprintf(label, sizeof label, "%s  %.12s", charging ? "󰂄" : "󰁹",
                 values[2] + (charging ? 3 : 4));
        rightbaritem(&end, &right, left, ClkStatusText, label);
    }
    if (*values[4]) {
        snprintf(label, sizeof label, "󰃠  %.12s", values[4]);
        rightbaritem(&end, &right, left, ClkStatusText, label);
    }

    titleend = right;
    snprintf(clocklabel, sizeof clocklabel, "󰥔  %s", values[3]);
    width = TEXTW(clocklabel);
    clockx = MAX(left, (m->ww - width) / 2);
    if (clockx + width + BarGap <= right) {
        addbaritem(&end, clockx, width, SchemeBarClock, BarSingle, ClkStatusText, 0, clocklabel);
        titleend = clockx - BarGap;
    }
    if (m->sel && titleend - left >= lrpad + 8) {
        width = MIN(320, MIN((int)TEXTW(m->sel->name), titleend - left));
        addbaritem(&end, left, width, SchemeBar, BarSingle, ClkWinTitle, 0, m->sel->name);
    }
    return end - items;
}

static unsigned int
barclick(Monitor *m, int x, Arg *arg)
{
    BarItem items[BarCapacity];
    size_t i, count = layoutbar(m, items);

    for (i = 0; i < count; i++)
        if (x >= items[i].x && x < items[i].x + items[i].width) {
            arg->ui = items[i].tag;
            return items[i].click;
        }
    return ClkWinTitle;
}

static void
barrounded(int x, int y, int width, int height, int radius, unsigned long color)
{
    int d = 2 * MIN(radius, MIN(width, height) / 2);

    XSetForeground(dpy, drw->gc, color);
    XFillRectangle(dpy, drw->drawable, drw->gc, x + d / 2, y, width - d, height);
    XFillRectangle(dpy, drw->drawable, drw->gc, x, y + d / 2, width, height - d);
    XFillArc(dpy, drw->drawable, drw->gc, x, y, d, d, 0, 360 * 64);
    XFillArc(dpy, drw->drawable, drw->gc, x + width - d, y, d, d, 0, 360 * 64);
    XFillArc(dpy, drw->drawable, drw->gc, x, y + height - d, d, d, 0, 360 * 64);
    XFillArc(dpy, drw->drawable, drw->gc, x + width - d, y + height - d, d, d, 0, 360 * 64);
}

void
drawbar(Monitor *m)
{
    BarItem items[BarCapacity];
    size_t i, count;
    int height = bh - 2 * BarInset;
    int start[BarGroupCount] = {0, m->ww, m->ww};
    int end[BarGroupCount] = {0};
    int group;
    Clr *colors;

    if (!m->showbar)
        return;
    drw_setscheme(drw, scheme[SchemeBar]);
    drw_rect(drw, 0, 0, m->ww, bh, 1, 1);
    count = layoutbar(m, items);
    for (i = 0; i < count; i++) {
        const BarItem *item = &items[i];

        if ((group = item->group) != BarSingle) {
            start[group] = MIN(start[group], item->x);
            end[group] = MAX(end[group], item->x + item->width);
        }
    }
    for (group = BarWorkspaces; group < BarGroupCount; group++)
        if (end[group] > start[group])
            barrounded(start[group] - BarPad, BarInset, end[group] - start[group] + 2 * BarPad,
                       height, height / 2, scheme[SchemePanel][ColBg].pixel);

    for (i = 0; i < count; i++) {
        const BarItem *item = &items[i];
        int textinset = MIN(5, MIN(item->width / 4, lrpad / 2));

        colors = scheme[item->colors];
        if (item->group == BarSingle && item->colors == SchemeBarClock)
            barrounded(item->x - BarPad, BarInset, item->width + 2 * BarPad, height,
                       height / 2, colors[ColBg].pixel);
        else if (item->colors == SchemeBarActive || item->colors == SchemePanelUrgent)
            barrounded(item->x, BarInset + 2, item->width, height - 4, 6, colors[ColBg].pixel);
        drw_setscheme(drw, colors);
        drw_text(drw, item->x + textinset, BarInset + 2, item->width - 2 * textinset,
                 height - 4, lrpad / 2 - textinset, item->label, 0);
        if (item->click == ClkTagBar && item->colors == SchemePanel)
            drw_rect(drw, item->x + item->width / 2 - 2, bh - BarInset - 3, 4, 1, 1, 0);
    }
    drw_map(drw, m->barwin, 0, 0, m->ww, bh);
}
