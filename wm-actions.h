/* Included after dwm's internal declarations and the layouts in config.h. */
static unsigned int
freeworkspacetag(void)
{
    Monitor *m;
    Client *c;
    unsigned int bit;
    unsigned int used = primarytags | SCRATCHTAG;

    for (m = mons; m; m = m->next) {
        used |= m->assignedtag | m->tagset[m->seltags];
        for (c = m->clients; c; c = c->next)
            used |= c->tags;
    }
    for (bit = 1; bit & TAGMASK; bit <<= 1)
        if (!(used & bit))
            return bit;
    return 0;
}

static Monitor *
workspaceowner(Monitor *current, unsigned int tagmask)
{
    Monitor *m;

    if (!(tagmask & (TAGMASK & ~SCRATCHTAG)))
        return current;
    for (m = mons; m; m = m->next)
        if (m->assignedtag & tagmask)
            return m;
    return current->assignedtag ? mons : current;
}

static unsigned int
localtags(const Monitor *current)
{
    Monitor *m;
    unsigned int assigned = 0;

    if (current->assignedtag)
        return current->assignedtag | SCRATCHTAG;
    for (m = mons; m; m = m->next)
        assigned |= m->assignedtag;
    return TAGMASK & ~assigned;
}

static unsigned int
bartags(const Monitor *m)
{
    if (m->assignedtag)
        return m->assignedtag | (m->tagset[m->seltags] & SCRATCHTAG);
    return localtags(m);
}

static void
followtag(const Arg *arg)
{
    if (selmon->sel) {
        tag(arg);
        view(arg);
    }
}

static unsigned int
windowviewtag(const Client *c)
{
    /* Reveal one tag when a window is hidden, keeping an existing combined view. */
    return ISVISIBLE(c) ? 0 : c->tags & (0U - c->tags);
}

static void
warpmon(Monitor *m)
{
    XEvent ev;
    int x, y;

    if (!dpy || !m)
        return;
    if (m->sel && ISVISIBLE(m->sel)) {
        x = m->sel->x + m->sel->w / 2;
        y = m->sel->y + m->sel->h / 2;
    } else {
        x = m->wx + m->ww / 2;
        y = m->wy + m->wh / 2;
    }
    XWarpPointer(dpy, None, root, 0, 0, 0, 0, x, y);
    XSync(dpy, False);
    while (XCheckMaskEvent(dpy, EnterWindowMask, &ev))
        ;
}

static void
followmon(const Arg *arg)
{
    Client *c = selmon->sel;
    Monitor *m;

    if (!c || !mons->next)
        return;
    m = dirtomon(arg->i);
    if (m == selmon)
        return;
    sendmon(c, m);
    unfocus(selmon->sel, 0);
    selmon = m;
    focus(c);
    restack(selmon);
    warpmon(selmon);
}

static void
activatewindow(Client *c)
{
    unsigned int tagmask = windowviewtag(c);
    int changed_mon = (c->mon != selmon);

    if (changed_mon) {
        unfocus(selmon->sel, 0);
        selmon = c->mon;
    }
    if (tagmask)
        view(&(Arg){.ui = tagmask});
    focus(c);
    restack(selmon);
    if (changed_mon)
        warpmon(selmon);
}

static void
togglescratch(const Arg *arg)
{
    if (selmon->tagset[selmon->seltags] == arg->ui)
        view(&(Arg){0});
    else
        view(arg);
}

static void
scratchterminal(const Arg *arg)
{
    Client *client;
    const char *command[] = { "dwm-action", "scratch-terminal", NULL };

    if (selmon->tagset[selmon->seltags] == arg->ui) {
        view(&(Arg){0});
        return;
    }
    view(arg);
    for (client = selmon->clients; client; client = client->next)
        if (client->tags & arg->ui)
            return;
    spawn(&(Arg){.v = command});
}

static void
fullscreen(const Arg *arg)
{
    (void)arg;
    if (selmon->sel)
        setfullscreen(selmon->sel, !selmon->sel->isfullscreen);
}

static void
maximize(const Arg *arg)
{
    if (selmon->lt[selmon->sellt] == arg->v)
        setlayout(&(Arg){0});
    else
        setlayout(arg);
}

static void
movetiled(const Arg *arg)
{
    Client *client = selmon->sel;
    Client *target, *candidate;
    Client **before;

    if (!client || client->isfloating || !selmon->lt[selmon->sellt]->arrange)
        return;

    if (arg->i > 0) {
        target = nexttiled(client->next);
        if (!target)
            return;
        detach(client);
        client->next = target->next;
        target->next = client;
    } else {
        target = NULL;
        for (candidate = nexttiled(selmon->clients); candidate && candidate != client;
             candidate = nexttiled(candidate->next))
            target = candidate;
        if (!target)
            return;
        detach(client);
        for (before = &selmon->clients; *before != target; before = &(*before)->next)
            ;
        client->next = target;
        *before = client;
    }
    arrange(selmon);
}
