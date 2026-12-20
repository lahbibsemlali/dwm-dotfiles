#include <fcntl.h>
#include <limits.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

typedef struct {
    int x, y, w, h;
    unsigned int assignedtag, tags[2], seltags;
    TagLayout current;
    TagLayout views[LENGTH(tags) + 1];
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
            .x = m->mx, .y = m->my, .w = m->mw, .h = m->mh,
            .assignedtag = m->assignedtag, .tags = {m->tagset[0], m->tagset[1]},
            .seltags = m->seltags, .current = currentlayout(m),
            .selected = m->sel ? m->sel->win : None,
        };
        memcpy(state.views, m->views, sizeof state.views);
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
    char candidate[PATH_MAX];
    const char *desktop = getenv("DWM_DESKTOP");
    const char *target = "/proc/self/exe";
    char *const args[] = {"dwm", "--resume", descriptor, NULL};
    (void)arg;

    if (desktop && *desktop &&
        snprintf(candidate, sizeof candidate, "%s/.build/dwm", desktop) < (int)sizeof candidate &&
        access(candidate, X_OK) == 0)
        target = candidate;

    if (!file || !writestate(file) || fcntl(fileno(file), F_SETFD, 0) < 0 ||
        fcntl(ConnectionNumber(dpy), F_SETFD, FD_CLOEXEC) < 0 ||
        !XGetWindowAttributes(dpy, root, &attributes)) {
        fputs("dwm: could not save the session for restart\n", stderr);
    } else {
        snprintf(descriptor, sizeof descriptor, "%d", fileno(file));
        XSelectInput(dpy, root, attributes.your_event_mask & ~SubstructureRedirectMask);
        XSync(dpy, False);
        execv(target, args);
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
            size_t i, j;
            for (i = 0; i < saved.monitors; i++) {
                const SavedMonitor *state = &savedmonitors[i];
                if (state->seltags > 1 || !validlayout(&state->current) ||
                    !state->tags[0] || (state->tags[0] & ~TAGMASK) ||
                    !state->tags[1] || (state->tags[1] & ~TAGMASK))
                    break;
                for (j = 0; j < LENGTH(state->views) && validlayout(&state->views[j]); j++);
                if (j != LENGTH(state->views))
                    break;
            }
            if (i == saved.monitors) {
                fclose(file);
#ifdef __linux__
                /* Linux names the process "exe" after re-executing /proc/self/exe. */
                if (prctl(PR_SET_NAME, "dwm", 0L, 0L, 0L) < 0)
                    perror("dwm: restore process name");
#endif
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
        memcpy(m->views, state->views, sizeof state->views);
        applylayout(m, &state->current);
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
