#include <X11/Xresource.h>

static const char *
resource(XrmDatabase db, const char *key)
{
    XrmValue value;
    char *type;

    if (!db || !XrmGetResource(db, key, key, &type, &value) ||
        strcmp(type, "String") || !value.size || value.addr[value.size - 1])
        return NULL;
    return value.addr;
}

static void
loadresources(void)
{
    static const char *const schemes[] = {
        [SchemeNorm] = "normal", [SchemeSel] = "selected", [SchemeBar] = "bar",
        [SchemePanel] = "panel", [SchemePanelIdle] = "idle", [SchemePanelUrgent] = "urgent",
        [SchemeBarActive] = "active", [SchemeBarClock] = "clock",
    };
    static const char *const channels[] = { "foreground", "background", "border" };
    static char overrides[LENGTH(colors)][LENGTH(channels)][8];
    static char font[256];
    const char *home = getenv("HOME"), *value, *server = XResourceManagerString(dpy);
    XrmDatabase db = NULL;
    char key[64], *path;
    size_t i, j, length;

    XrmInitialize();
    if (server)
        db = XrmGetStringDatabase(server);
    if (home && *home) {
        length = strlen(home) + sizeof "/.Xresources";
        path = ecalloc(length, 1);
        snprintf(path, length, "%s/.Xresources", home);
        XrmCombineFileDatabase(path, &db, True);
        free(path);
    }
    if ((value = resource(db, "dwm.gaps")) && *value && strlen(value) <= 2 &&
        strspn(value, "0123456789") == strlen(value) && atoi(value) <= 48)
        gappx = atoi(value);
    if ((value = resource(db, "dwm.font")) && *value && strlen(value) < sizeof font) {
        strcpy(font, value);
        fonts[0] = font;
    }
    for (i = 0; i < LENGTH(schemes); i++)
        for (j = 0; j < LENGTH(channels); j++) {
            snprintf(key, sizeof key, "dwm.%s.%s", schemes[i], channels[j]);
            value = resource(db, key);
            if (value && strlen(value) == 7 && value[0] == '#' &&
                strspn(value + 1, "0123456789abcdefABCDEF") == 6) {
                memcpy(overrides[i][j], value, 8);
                colors[i][j] = overrides[i][j];
            }
        }
    if (db)
        XrmDestroyDatabase(db);
}
