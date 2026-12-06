#include <fcntl.h>
#include <limits.h>

typedef struct {
    int x, y, w, h;
    unsigned int assignedtag, tags[2], seltags, sellt;
    int showbar, nmaster;
    float mfact;
    size_t layouts[2];
    Window selected;
} SavedMonitor;

typedef struct {
    Window win;
    int monitor, x, y, w, h, floating;
    unsigned int tags;
} SavedClient;

static struct {
    size_t monitors, clients;
    int selected;
} saved;
static SavedMonitor *savedmonitors;
static SavedClient *savedclients;

static int
writestate(FILE *file)
{
    Monitor *m;
    Client *c;

    saved.monitors = saved.clients = 0;
    saved.selected = selmon->num;
    for (m = mons; m; m = m->next) {
        saved.monitors++;
        for (c = m->clients; c; c = c->next)
            saved.clients++;
    }
    if (fwrite(&saved, sizeof saved, 1, file) != 1)
        return 0;
    for (m = mons; m; m = m->next) {
        SavedMonitor state = {
            m->mx, m->my, m->mw, m->mh, m->assignedtag,
            {m->tagset[0], m->tagset[1]}, m->seltags, m->sellt, m->showbar,
            m->nmaster, m->mfact, {m->lt[0] - layouts, m->lt[1] - layouts},
            m->sel ? m->sel->win : None,
        };
        if (fwrite(&state, sizeof state, 1, file) != 1)
            return 0;
    }
    for (m = mons; m; m = m->next)
        for (c = m->clients; c; c = c->next) {
            SavedClient state = {c->win, m->num, c->x, c->y, c->w, c->h, c->isfloating, c->tags};
            if (c->isfullscreen) {
                state.x = c->oldx;
                state.y = c->oldy;
                state.w = c->oldw;
                state.h = c->oldh;
                state.floating = c->oldstate;
            }
            if (fwrite(&state, sizeof state, 1, file) != 1)
                return 0;
        }
    return fflush(file) == 0 && fseek(file, 0, SEEK_SET) == 0;
}

static void
restart(const Arg *arg)
{
    XWindowAttributes attributes;
    FILE *file = tmpfile();
    char descriptor[32];
    char *const args[] = {"dwm", "--resume", descriptor, NULL};
    (void)arg;

    if (!file || !writestate(file) || fcntl(fileno(file), F_SETFD, 0) < 0 ||
        fcntl(ConnectionNumber(dpy), F_SETFD, FD_CLOEXEC) < 0 ||
        !XGetWindowAttributes(dpy, root, &attributes)) {
        fputs("dwm: could not save the session for restart\n", stderr);
    } else {
        snprintf(descriptor, sizeof descriptor, "%d", fileno(file));
        XSelectInput(dpy, root, attributes.your_event_mask & ~SubstructureRedirectMask);
        XSync(dpy, False);
        execv("/proc/self/exe", args);
        perror("dwm: restart");
        XSelectInput(dpy, root, attributes.your_event_mask);
    }
    if (file)
        fclose(file);
}

static void
readstate(const char *descriptor)
{
    FILE *file;
    long fd;
    char *end;

    fd = strtol(descriptor, &end, 10);
    if (!*descriptor || *end || fd < 3 || fd > INT_MAX || !(file = fdopen(fd, "rb")))
        return;
    if (fread(&saved, sizeof saved, 1, file) == 1 && saved.monitors &&
        saved.monitors <= 128 && saved.clients <= 65536) {
        savedmonitors = ecalloc(saved.monitors, sizeof *savedmonitors);
        savedclients = ecalloc(MAX(1, saved.clients), sizeof *savedclients);
        if (fread(savedmonitors, sizeof *savedmonitors, saved.monitors, file) == saved.monitors &&
            fread(savedclients, sizeof *savedclients, saved.clients, file) == saved.clients) {
            size_t i;
            for (i = 0; i < saved.monitors; i++) {
                const SavedMonitor *state = &savedmonitors[i];
                if (state->seltags > 1 || state->sellt > 1 || state->layouts[0] >= LENGTH(layouts) ||
                    state->layouts[1] >= LENGTH(layouts))
                    break;
            }
            if (i == saved.monitors) {
                fclose(file);
                return;
            }
        }
        free(savedmonitors);
        free(savedclients);
        savedmonitors = NULL;
        savedclients = NULL;
    }
    fclose(file);
}

static void
restoremonitors(void)
{
    Monitor *m;
    const SavedMonitor *state;
    size_t count = 0;

    if (!savedmonitors)
        return;
    for (m = mons; m; m = m->next, count++) {
        if (count == saved.monitors)
            break;
        state = &savedmonitors[count];
        if (m->mx != state->x || m->my != state->y || m->mw != state->w || m->mh != state->h)
            break;
    }
    if (m || count != saved.monitors)
        return;
    for (m = mons, count = 0; m; m = m->next, count++) {
        state = &savedmonitors[count];
        m->assignedtag = state->assignedtag;
        m->tagset[0] = state->tags[0];
        m->tagset[1] = state->tags[1];
        m->seltags = state->seltags;
        m->sellt = state->sellt;
        m->showbar = state->showbar;
        m->nmaster = state->nmaster;
        m->mfact = state->mfact;
        m->lt[0] = &layouts[state->layouts[0]];
        m->lt[1] = &layouts[state->layouts[1]];
        snprintf(m->ltsymbol, sizeof m->ltsymbol, "%s", m->lt[m->sellt]->symbol);
        updatebarpos(m);
        if (m->num == saved.selected)
            selmon = m;
    }
}

static void
restoreclient(Client *c)
{
    for (size_t i = 0; savedclients && i < saved.clients; i++) {
        const SavedClient *state = &savedclients[i];
        Monitor *m;
        unsigned int tags;

        if (state->win != c->win)
            continue;
        for (m = mons; m && m->num != state->monitor; m = m->next);
        m = workspaceowner(m ? m : c->mon, state->tags);
        tags = state->tags & localtags(m);
        if (tags) {
            c->mon = m;
            c->tags = tags;
        }
        c->x = state->x;
        c->y = state->y;
        c->w = state->w;
        c->h = state->h;
        c->isfloating = state->floating;
        break;
    }
}

static void
finishrestore(void)
{
    Monitor *m;
    Client *c, *active = NULL;

    if (!savedclients)
        return;
    for (size_t i = saved.clients; i > 0; i--)
        if ((c = wintoclient(savedclients[i - 1].win))) {
            detach(c);
            attach(c);
        }
    for (m = mons; m; m = m->next)
        if ((size_t)m->num < saved.monitors &&
            (c = wintoclient(savedmonitors[m->num].selected)) && c->mon == m && ISVISIBLE(c)) {
            if (m == selmon)
                active = c;
            else
                m->sel = c;
        }
    focus(active);
    arrange(NULL);
    free(savedmonitors);
    free(savedclients);
    savedmonitors = NULL;
    savedclients = NULL;
}
