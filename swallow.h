/* Window swallowing: terminal-launched GUI apps replace their parent terminal tile. */
#include <X11/Xlib-xcb.h>
#include <xcb/res.h>

static pid_t
winpid(Window w)
{
    pid_t result = 0;

    if (!dpy)
        return 0;

    xcb_connection_t *xcon = XGetXCBConnection(dpy);
    if (xcon) {
        xcb_res_client_id_spec_t spec = { .client = (uint32_t)w, .mask = XCB_RES_CLIENT_ID_MASK_LOCAL_CLIENT_PID };
        xcb_generic_error_t *err = NULL;
        xcb_res_query_client_ids_cookie_t cookie = xcb_res_query_client_ids(xcon, 1, &spec);
        xcb_res_query_client_ids_reply_t *reply = xcb_res_query_client_ids_reply(xcon, cookie, &err);

        if (reply) {
            xcb_res_client_id_value_iterator_t it = xcb_res_query_client_ids_ids_iterator(reply);
            for (; it.rem; xcb_res_client_id_value_next(&it)) {
                if (it.data->spec.mask & XCB_RES_CLIENT_ID_MASK_LOCAL_CLIENT_PID) {
                    uint32_t *val = xcb_res_client_id_value_value(it.data);
                    if (val && *val > 0) {
                        result = (pid_t)*val;
                        break;
                    }
                }
            }
            free(reply);
        }
        free(err);
    }

    if (result <= 0) {
        Atom pid_atom = XInternAtom(dpy, "_NET_WM_PID", False);
        Atom actual_type = None;
        int actual_format = 0;
        unsigned long count = 0, remaining = 0;
        unsigned char *data = NULL;

        if (XGetWindowProperty(dpy, w, pid_atom, 0, 1, False, XA_CARDINAL,
                               &actual_type, &actual_format, &count, &remaining,
                               &data) == Success && data) {
            if (actual_type == XA_CARDINAL && actual_format == 32 && count == 1)
                result = (pid_t)(*(unsigned long *)data);
            XFree(data);
        }
    }

    return result;
}

static pid_t
getparentprocess(pid_t p)
{
    char path[64], buf[512];
    FILE *f;
    char *rparen;
    unsigned int ppid = 0;

    if (p <= 1)
        return 0;
    snprintf(path, sizeof path, "/proc/%u/stat", (unsigned int)p);
    if (!(f = fopen(path, "r")))
        return 0;
    if (!fgets(buf, sizeof buf, f)) {
        fclose(f);
        return 0;
    }
    fclose(f);
    rparen = strrchr(buf, ')');
    if (!rparen || sscanf(rparen + 2, "%*c %u", &ppid) != 1)
        return 0;
    return (pid_t)ppid;
}

static int
isdescprocess(pid_t p, pid_t c)
{
    while (p != c && c > 1)
        c = getparentprocess(c);
    return p > 0 && p == c;
}

static Client *
termforwin(const Client *w)
{
    Client *c;
    Monitor *m;

    if (!w->pid || w->isterminal || w->noswallow || w->isfloating)
        return NULL;
    for (m = mons; m; m = m->next) {
        for (c = m->clients; c; c = c->next) {
            if (c->isterminal && !c->swallowing && c->pid &&
                ISVISIBLE(c) && isdescprocess(c->pid, w->pid))
                return c;
        }
    }
    return NULL;
}

static Client *
swallowingclient(Window w)
{
    Client *c;
    Monitor *m;

    for (m = mons; m; m = m->next)
        for (c = m->clients; c; c = c->next)
            if (c->swallowing && c->swallowing->win == w)
                return c;
    return NULL;
}

static void
swallow(Client *p, Client *c)
{
    Window w;
    pid_t pid;
    int oldbw;

    if (c->noswallow || c->isterminal || c->isfloating)
        return;

    detach(c);
    detachstack(c);

    w = p->win;
    p->win = c->win;
    c->win = w;

    pid = p->pid;
    p->pid = c->pid;
    c->pid = pid;

    oldbw = p->oldbw;
    p->oldbw = c->oldbw;
    c->oldbw = oldbw;

    p->swallowing = c;
    XUnmapWindow(dpy, c->win);
    updatetitle(p);
    updatesizehints(p);
    XMoveResizeWindow(dpy, p->win, p->x, p->y, p->w, p->h);
    arrange(p->mon);
    configure(p);
    focus(p);
    updateclientlist();
}

static void
unswallow(Client *c, int destroyed)
{
    Client *s = c->swallowing;
    XWindowChanges wc;

    if (!s)
        return;

    if (!destroyed) {
        wc.border_width = c->oldbw;
        XGrabServer(dpy);
        XSetErrorHandler(xerrordummy);
        XSelectInput(dpy, c->win, NoEventMask);
        XConfigureWindow(dpy, c->win, CWBorderWidth, &wc);
        XUngrabButton(dpy, AnyButton, AnyModifier, c->win);
        setclientstate(c, WithdrawnState);
        XSync(dpy, False);
        XSetErrorHandler(xerror);
        XUngrabServer(dpy);
    }

    if (c->isfullscreen)
        setfullscreen(c, 0);
    c->isfakefullscreen = 0;

    c->win = s->win;
    c->pid = s->pid;
    c->oldbw = s->oldbw;
    c->swallowing = NULL;
    free(s);

    updatetitle(c);
    updatesizehints(c);
    XMapWindow(dpy, c->win);
    arrange(c->mon);
    focus(c);
    updateclientlist();
}
