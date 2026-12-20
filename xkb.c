#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XKBrules.h>

static void
layout_code(const char *raw, char out[8])
{
    if (strcmp(raw, "us") == 0 || strcmp(raw, "gb") == 0) {
        strcpy(out, "EN");
        return;
    }
    if (strcmp(raw, "ara") == 0 || strcmp(raw, "ar") == 0) {
        strcpy(out, "AR");
        return;
    }
    size_t n = 0;
    for (const char *p = raw; *p && n < 2; p++)
        if (isalnum((unsigned char)*p))
            out[n++] = (char)toupper((unsigned char)*p);
    if (n == 0) {
        strcpy(out, "KB");
        return;
    }
    out[n] = '\0';
}

static int
count_groups(Display *display, const char *layouts)
{
    int count = 0;

    if (layouts && *layouts) {
        count = 1;
        for (const char *p = layouts; *p; p++)
            if (*p == ',')
                count++;
    }
    if (count < 2) {
        XkbDescPtr xkb = XkbGetMap(display, 0, XkbUseCoreKbd);
        if (xkb) {
            if (XkbGetControls(display, XkbGroupsWrapMask, xkb) == Success &&
                xkb->ctrls && xkb->ctrls->num_groups > count)
                count = xkb->ctrls->num_groups;
            XkbFreeKeyboard(xkb, 0, True);
        }
    }
    return count > 0 ? count : 1;
}

static void
nth_token(const char *csv, int index, char *out, size_t size)
{
    const char *start = csv;
    int current = 0;

    out[0] = '\0';
    if (!csv || index < 0)
        return;
    while (*start && current < index) {
        if (*start == ',')
            current++;
        start++;
    }
    if (current != index)
        return;
    const char *end = strchr(start, ',');
    size_t len = end ? (size_t)(end - start) : strlen(start);
    if (len >= size)
        len = size - 1;
    memcpy(out, start, len);
    out[len] = '\0';
}

static int
print_current_layout(Display *display, int group)
{
    XkbRF_VarDefsRec vd = {0};
    char token[32] = {0};
    char code[8] = {0};

    if (XkbRF_GetNamesProp(display, NULL, &vd)) {
        nth_token(vd.layout, group, token, sizeof token);
        free(vd.model);
        free(vd.layout);
        free(vd.variant);
        free(vd.options);
    }
    if (!token[0]) {
        XkbDescPtr xkb = XkbGetKeyboard(display, XkbAllComponentsMask, XkbUseCoreKbd);
        if (xkb && xkb->names && group >= 0 && group < XkbNumKbdGroups &&
            xkb->names->groups[group] != None) {
            char *name = XGetAtomName(display, xkb->names->groups[group]);
            if (name) {
                if (strstr(name, "English"))
                    strcpy(token, "us");
                else if (strstr(name, "Arabic"))
                    strcpy(token, "ara");
                else
                    snprintf(token, sizeof token, "%s", name);
                XFree(name);
            }
        }
        if (xkb)
            XkbFreeKeyboard(xkb, 0, True);
    }
    if (!token[0])
        snprintf(token, sizeof token, "g%d", group);
    layout_code(token, code);
    puts(code);
    return 0;
}

int
main(int argc, char **argv)
{
    Display *display;
    XkbStateRec state;
    int group, result;

    if (argc != 2 || (strcmp(argv[1], "us") && strcmp(argv[1], "toggle") && strcmp(argv[1], "get"))) {
        fprintf(stderr, "Usage: dwm-xkb us|toggle|get\n");
        return 2;
    }
    display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "dwm-xkb: cannot open X display\n");
        return 1;
    }
    if (XkbGetState(display, XkbUseCoreKbd, &state) != Success) {
        XCloseDisplay(display);
        return 1;
    }
    if (strcmp(argv[1], "get") == 0) {
        result = print_current_layout(display, state.group);
        XCloseDisplay(display);
        return result;
    }
    if (strcmp(argv[1], "toggle") == 0) {
        XkbRF_VarDefsRec vd = {0};
        int groups = 2;

        if (XkbRF_GetNamesProp(display, NULL, &vd)) {
            groups = count_groups(display, vd.layout);
            free(vd.model);
            free(vd.layout);
            free(vd.variant);
            free(vd.options);
        } else {
            groups = count_groups(display, NULL);
        }
        group = groups > 1 ? (state.group + 1) % groups : 0;
    } else {
        group = 0;
    }
    result = XkbLockGroup(display, XkbUseCoreKbd, group);
    XCloseDisplay(display);
    return result ? 0 : 1;
}
