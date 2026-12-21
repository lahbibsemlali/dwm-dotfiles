#include <X11/XF86keysym.h>
#include "palette.h"

static const unsigned int borderpx = 1;
static int gappx = 6;
static const unsigned int snap = 24;
static const int showbar = 1;
static const int topbar = 1;
static const int resizehints = 0;
static const int lockfullscreen = 1;
static const int refreshrate = 60;
static const float mfact = 0.57;
static const int nmaster = 1;
static const char *fonts[] = {
    "JetBrainsMono Nerd Font:size=10", "Noto Sans:size=10", "Noto Color Emoji:size=10",
};
static const char *colors[][3] = {
    [SchemeNorm] = { DWM_FOREGROUND, DWM_BACKGROUND, DWM_BORDER },
    [SchemeSel]  = { DWM_ACCENT_INK, DWM_ACCENT, DWM_ACCENT },
    [SchemeBar] = { DWM_POPUP_MUTED, DWM_POPUP_BACKGROUND, DWM_POPUP_SUBTLE_BORDER },
    [SchemePanel] = { DWM_POPUP_FOREGROUND, DWM_POPUP_SURFACE, DWM_POPUP_SURFACE },
    [SchemePanelIdle] = { DWM_POPUP_MUTED, DWM_POPUP_SURFACE, DWM_POPUP_SURFACE },
    [SchemePanelUrgent] = { DWM_POPUP_DANGER, DWM_POPUP_DANGER_SURFACE, DWM_POPUP_DANGER_SURFACE },
    [SchemeBarActive] = { DWM_POPUP_ACCENT_INK, DWM_POPUP_ACCENT, DWM_POPUP_ACCENT },
    [SchemeBarClock] = { DWM_POPUP_LAVENDER, DWM_POPUP_SURFACE, DWM_POPUP_SURFACE },
};

static const char *tags[] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" };
#define SCRATCHTAG (1U << 9)
static const unsigned int primarytags = (1U << 0) | (1U << 1);
static const Rule rules[] = {
    /* class (or substring), instance, title, tag mask, floating, isterminal, noswallow, monitor */
    { "kitty",          NULL, NULL, 0,          0, 1, 0, -1 },
    { "Brave",          NULL, NULL, 1U << 1,    0, 0, 1,  0 },
    { "brave-origin",   NULL, NULL, 1U << 1,    0, 0, 1,  0 },
    { "Pavucontrol",    NULL, NULL, 0,          1, 0, 1, -1 },
    { "pavucontrol",    NULL, NULL, 0,          1, 0, 1, -1 },
    { "Blueman",        NULL, NULL, 0,          1, 0, 1, -1 },
    { "copyq",          NULL, NULL, 0,          1, 0, 1, -1 },
    { "CopyQ",          NULL, NULL, 0,          1, 0, 1, -1 },
    { "dwm-scratch",    NULL, NULL, SCRATCHTAG, 1, 1, 0, -1 },
    { "dwm-mits",       NULL, NULL, 0,          1, 0, 1, -1 },
};

static const Layout layouts[] = {
    { "TILE", tile },
    { "FLOAT", NULL },
    { "MAX", monocle },
};

#include "wm-actions.h"

#define MOD Mod4Mask
#define RUN(mod, symbol, command) { mod, symbol, spawn, { .v = (const char *[]){ "dwm-action", command, NULL } } }
#define TAGKEYS(symbol, index) \
    { MOD, symbol, view, { .ui = 1U << index } }, \
    { MOD|ShiftMask, symbol, followtag, { .ui = 1U << index } }, \
    { MOD|ControlMask, symbol, toggleview, { .ui = 1U << index } }

/* Upstream spawn() fills this monitor argument before launching the menu. */
static char dmenumon[12] = "0";
static const char *dmenucmd[] = { "dwm-action", "launcher", dmenumon, NULL };

static const Key keys[] = {
    RUN(MOD, XK_Return, "terminal"),
    RUN(MOD|Mod1Mask, XK_Return, "project-terminal"),
    RUN(MOD, XK_b, "browser"),
    RUN(MOD, XK_e, "files"),
    { MOD, XK_space, spawn, {.v = dmenucmd} },
    RUN(MOD, XK_w, "windows"),
    RUN(MOD|ShiftMask, XK_space, "layout"),
    RUN(MOD, XK_v, "clipboard"),
    RUN(MOD, XK_period, "emoji"),
    RUN(MOD, XK_h, "help"),
    RUN(MOD|Mod1Mask, XK_b, "bluetooth"),
    RUN(MOD|Mod1Mask, XK_n, "nvim-help"),
    RUN(MOD|Mod1Mask, XK_e, "network"),
    RUN(MOD|Mod1Mask, XK_a, "audio"),
    RUN(MOD|Mod1Mask, XK_d, "status-menu"),
    RUN(MOD|Mod1Mask, XK_m, "displays"),
    RUN(MOD|Mod1Mask, XK_l, "night-light"),
    RUN(MOD|Mod1Mask, XK_c, "caffeine"),
    RUN(MOD|ShiftMask, XK_t, "mits-add"),
    RUN(MOD|ShiftMask, XK_n, "notifications"),
    RUN(MOD|ShiftMask, XK_e, "power"),
    RUN(MOD|ShiftMask, XK_w, "wallpaper"),
    RUN(ControlMask|Mod1Mask, XK_l, "lock"),
    RUN(0, XK_Print, "screenshot"),
    RUN(MOD, XK_Print, "screenshot"),
    RUN(MOD|ShiftMask, XK_Print, "record"),
    RUN(0, XF86XK_MonBrightnessUp, "brightness-up"),
    RUN(0, XF86XK_MonBrightnessDown, "brightness-down"),
    RUN(0, XF86XK_AudioRaiseVolume, "volume-up"),
    RUN(0, XF86XK_AudioLowerVolume, "volume-down"),
    RUN(0, XF86XK_AudioMute, "mute"),
    RUN(0, XF86XK_AudioMicMute, "mic-mute"),
    RUN(0, XF86XK_AudioPlay, "play"),
    RUN(0, XF86XK_AudioPause, "play"),
    RUN(0, XF86XK_AudioNext, "next"),
    RUN(0, XF86XK_AudioPrev, "previous"),
    { MOD, XK_q, killclient, {0} },
    { MOD|ShiftMask, XK_q, quit, {0} },
    { MOD|ShiftMask, XK_r, restart, {0} },
    { MOD|Mod1Mask, XK_w, togglebar, {0} },
    { MOD, XK_t, setlayout, {.v = &layouts[0]} },
    { MOD, XK_m, setlayout, {.v = &layouts[1]} },
    { MOD, XK_f, maximize, {.v = &layouts[2]} },
    { MOD|ShiftMask, XK_f, fullscreen, {0} },
    { MOD|ShiftMask, XK_v, togglefloating, {0} },
    { MOD, XK_Tab, view, {0} },
    { MOD, XK_s, togglescratch, {.ui = SCRATCHTAG} },
    { MOD, XK_grave, scratchterminal, {.ui = SCRATCHTAG} },
    { MOD|ShiftMask, XK_s, tag, {.ui = SCRATCHTAG} },
    { MOD, XK_j, focusstack, {.i = +1} },
    { MOD, XK_k, focusstack, {.i = -1} },
    { MOD, XK_l, focusstack, {.i = +1} },
    { MOD|ControlMask, XK_h, focusstack, {.i = -1} },
    { MOD, XK_Down, focusstack, {.i = +1} },
    { MOD, XK_Up, focusstack, {.i = -1} },
    { MOD, XK_Right, focusstack, {.i = +1} },
    { MOD, XK_Left, focusstack, {.i = -1} },
    { MOD|ShiftMask, XK_j, movetiled, {.i = +1} },
    { MOD|ShiftMask, XK_k, movetiled, {.i = -1} },
    { MOD|ShiftMask, XK_l, movetiled, {.i = +1} },
    { MOD|ShiftMask, XK_h, movetiled, {.i = -1} },
    { MOD|ControlMask, XK_Right, setmfact, {.f = +0.03} },
    { MOD|ControlMask, XK_Left, setmfact, {.f = -0.03} },
    { MOD|ControlMask, XK_Up, incnmaster, {.i = +1} },
    { MOD|ControlMask, XK_Down, incnmaster, {.i = -1} },
    { MOD|ShiftMask, XK_Return, zoom, {0} },
    { MOD, XK_o, focusmon, {.i = +1} },
    { MOD|ShiftMask, XK_o, followmon, {.i = +1} },
    { MOD, XK_comma, focusmon, {.i = -1} },
    { MOD, XK_slash, focusmon, {.i = +1} },
    { MOD|ShiftMask, XK_comma, tagmon, {.i = -1} },
    { MOD|ShiftMask, XK_slash, tagmon, {.i = +1} },
    TAGKEYS(XK_1, 0),
    TAGKEYS(XK_2, 1),
    TAGKEYS(XK_3, 2),
    TAGKEYS(XK_4, 3),
    TAGKEYS(XK_5, 4),
    TAGKEYS(XK_6, 5),
    TAGKEYS(XK_7, 6),
    TAGKEYS(XK_8, 7),
    TAGKEYS(XK_9, 8),
    TAGKEYS(XK_0, 9),
};

static const Button buttons[] = {
    { ClkLtSymbol, 0, Button1, setlayout, {0} },
    { ClkLtSymbol, 0, Button3, setlayout, {.v = &layouts[2]} },
    { ClkWinTitle, 0, Button2, zoom, {0} },
    { ClkStatusText, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "status-menu", NULL }} },
    { ClkPanelNetwork, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "network", NULL }} },
    { ClkPanelBluetooth, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "bluetooth", NULL }} },
    { ClkPanelVolume, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "audio", NULL }} },
    { ClkPanelVolume, 0, Button3, spawn, {.v = (const char *[]){ "dwm-action", "mute", NULL }} },
    { ClkPanelVolume, 0, Button4, spawn, {.v = (const char *[]){ "dwm-action", "volume-up", NULL }} },
    { ClkPanelVolume, 0, Button5, spawn, {.v = (const char *[]){ "dwm-action", "volume-down", NULL }} },
    { ClkPanelMic, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "mic-mute", NULL }} },
    { ClkPanelDnd, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "dnd-toggle", NULL }} },
    { ClkPanelCaffeine, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "caffeine", NULL }} },
    { ClkPanelLayout, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "layout", NULL }} },
    { ClkPanelMits, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "mits", NULL }} },
    { ClkPanelMits, 0, Button3, spawn, {.v = (const char *[]){ "dwm-action", "mits-add", NULL }} },
    { ClkPanelPower, 0, Button1, spawn, {.v = (const char *[]){ "dwm-action", "power", NULL }} },
    { ClkClientWin, MOD, Button1, movemouse, {0} },
    { ClkClientWin, MOD, Button2, togglefloating, {0} },
    { ClkClientWin, MOD, Button3, resizemouse, {0} },
    { ClkTagBar, 0, Button1, view, {0} },
    { ClkTagBar, 0, Button3, toggleview, {0} },
    { ClkTagBar, MOD, Button1, tag, {0} },
    { ClkTagBar, MOD, Button3, toggletag, {0} },
};
