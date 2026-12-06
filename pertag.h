/* Single tags keep separate settings. Combined views have one slot of their own. */
static size_t
viewindex(unsigned int mask)
{
    if (!mask || (mask & (mask - 1)))
        return LENGTH(tags);
    size_t index = 0;
    for (; mask > 1; mask >>= 1)
        index++;
    return index;
}

static TagLayout
currentlayout(const Monitor *m)
{
    return (TagLayout){
        .layouts = {m->lt[0] - layouts, m->lt[1] - layouts},
        .sellt = m->sellt, .showbar = m->showbar, .nmaster = m->nmaster,
        .mfact = m->mfact, .configured = 1,
    };
}

static int
validlayout(const TagLayout *state)
{
    return state->sellt < 2 && state->layouts[0] < LENGTH(layouts) &&
           state->layouts[1] < LENGTH(layouts);
}

static void
applylayout(Monitor *m, const TagLayout *state)
{
    m->lt[0] = &layouts[state->layouts[0]];
    m->lt[1] = &layouts[state->layouts[1]];
    m->sellt = state->sellt;
    m->nmaster = state->nmaster;
    m->mfact = state->mfact;
    m->showbar = state->showbar;
    snprintf(m->ltsymbol, sizeof m->ltsymbol, "%s", m->lt[m->sellt]->symbol);
    updatebarpos(m);
    if (m->barwin)
        XMoveResizeWindow(dpy, m->barwin, m->wx, m->by, m->ww, bh);
}

static void
saveview(Monitor *m)
{
    m->views[viewindex(m->tagset[m->seltags])] = currentlayout(m);
}

static void
loadview(Monitor *m)
{
    const TagLayout defaults = {
        .layouts = {0, 1 % LENGTH(layouts)}, .showbar = showbar,
        .nmaster = nmaster, .mfact = mfact,
    };
    const TagLayout *state = &m->views[viewindex(m->tagset[m->seltags])];

    applylayout(m, state->configured ? state : &defaults);
}
