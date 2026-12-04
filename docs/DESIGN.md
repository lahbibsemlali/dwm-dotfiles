# Design and technical decisions

## Starting point

The migration established Ly with a user-owned launcher, Xorg with Intel modesetting, libinput, PipeWire/WirePlumber, NetworkManager, BlueZ, a GTK portal, KDE polkit, Dunst, and XSecureLock through xss-lock. The user had already validated tap-to-click, suspend and resume, browser audio, captures, clipboard and authentication. The HDMI setup was fixed to use a separate native-resolution screen. The old wallpaper folder contains personal assets and stays private. The existing launcher and GTK portal link are backed up before deployment.

The baseline had separate theme files, an unthemed terminal entry, a simple keyboard-only utility list and a scratch tag with no launcher. The new setup keeps the same utilities and adds consistent theme tokens, keyboard and mouse access to common controls, and a command to open a floating terminal on the scratch tag. It preserves shell and terminal keymaps and uses a session-specific pixel density.

## Window management

| Candidate | Decision |
| --- | --- |
| Upstream dwm | Pin the 6.8 release using its upstream published SHA-256 and keep it separate from configuration. |
| Gaps | Maintain a small local patch against 6.8. Use six pixels only when there are multiple tiled windows. Single-window and monocle views keep their space. |
| External workspaces | Reserve tags 1 and 2 for the primary monitor. Assign the first free regular tag to each external monitor and route workspace keys to its owner. Keep the native dwm window transfer on disconnect. |
| Scratchpads and layouts | Use a floating Kitty rule on the existing scratch tag and a small compiled helper. Keep upstream tile, monocle and floating layouts with the established fullscreen shortcut. |
| Systray | Use the interactive bar, desktop controls and application shortcuts. There is no tray host, so apps that require one are outside this workflow. |
| Swallowing, additional layouts and session restoration | Leave out the extra window lifecycle and per-tag state. Projects and terminals can resume through their own workflows. |

The upstream gaps, scratchpads, systray, fullscreen and swallow patches were useful references. Several change the same dwm client, layout or bar code, and some versions target older releases. The build applies local patches for gaps, external workspaces, the native panel and Rofi window activation. The dwm-flexipatch repository shows how a broader patch collection is composed. [Upstream dwm source](https://git.suckless.org/dwm/) · [vanitygaps](https://dwm.suckless.org/patches/vanitygaps/) · [scratchpads](https://dwm.suckless.org/patches/scratchpads/) · [systray](https://dwm.suckless.org/patches/systray/) · [swallow](https://dwm.suckless.org/patches/swallow/) · [dwm-flexipatch](https://github.com/bakkeby/dwm-flexipatch)

Upstream source version is 6.8. The checked archive SHA-256 was `bcf540589ad174d4073f4efa658828411e2f5ba63196cfaf6b71363700f590b7`. The upstream screenshot was omitted from the vendored directory. [Release archives](https://dl.suckless.org/dwm/) · [Published checksums](https://dl.suckless.org/dwm/sha256sums.txt)

## Visual design and daily tools

The bar groups numbered workspaces and the active title on the left, centers the clock, and puts battery and controls on the right. The layout was inspired by dwm-titus. This implementation uses the native dwm X11 drawable, installed Nerd Font glyphs, and the existing desktop actions. Color identifies focus and urgency. dwm, Rofi and Dunst share a desktop palette. Kitty and the zsh prompt use Tokyo Night to match Neovim on the reference setup. Test coverage includes contrast for foreground text, selected text, secondary text and critical notices. GTK follows Adwaita dark for the session. Qt uses the GTK bridge where supported. [dwm-titus panel source](https://github.com/ChrisTitusTech/dwm-titus/blob/main/config/quickshell/panel/DwmPanel.qml) · [Tokyo Night for Kitty](https://github.com/folke/tokyonight.nvim/blob/main/extras/kitty/tokyonight_night.conf)

The native bar and root-window status text avoid another panel process. Rofi searches installed desktop entries and drives small action menus. It also stays in use for emoji selection via rofimoji. CopyQ handles both image and text clipboard data. Dunst keeps history within the session and handles volume and brightness feedback. OBS is available as an optional recorder. The optional night light uses direct XRandR gamma adjustment, without a geolocation service. The optional Picom setup uses GLX and VSync with shadows and animations disabled. [Arch font configuration](https://wiki.archlinux.org/title/Font_configuration) · [Arch GTK configuration](https://wiki.archlinux.org/title/GTK) · [Rofi](https://github.com/davatorium/rofi) · [Dunst control documentation](https://dunst-project.org/documentation/dunstctl/) · [Gammastep](https://gitlab.com/chinstrap/gammastep) · [Picom](https://github.com/yshui/picom)

Community references informed the compact screen layout and understated decoration. The palette, bindings and bundled wallpaper were created for this desktop. [r/unixporn dwm example](https://www.reddit.com/r/unixporn/comments/1y037gt/dwm_clean_and_minimal/) · [dwm-tudor configuration example](https://github.com/tudorioan1/dwm-tudor)

## Hardware and session choices

The reference laptop is a ThinkPad X1 Carbon Gen 6 with an Intel UHD 620. The existing Xorg modesetting driver accelerated OpenGL through Mesa. The display watcher reuses the working HDMI extension policy. X11 uses one Xft DPI across displays in this session. If the two panels have different pixel densities, favor application zoom, physical placement, or manual XRandR configuration.

Power Profiles Daemon was active and TLP was inactive during the audit. Battery thresholds read 0% start and 100% end. The ThinkPad profile selects its battery and backlight devices and preserves the established warning and dim behavior at low charge. It does not write charging thresholds or replace the power daemon. XSecureLock and xss-lock use the existing idle and sleep locking paths. [ThinkPad Gen 6 notes](https://wiki.archlinux.org/title/Lenovo_ThinkPad_X1_Carbon_(Gen_6)) · [Intel graphics](https://wiki.archlinux.org/title/Intel_graphics) · [XRandR](https://man.archlinux.org/man/xrandr.1.en) · [XSecureLock](https://github.com/google/xsecurelock)

X11 screen sharing uses native capture in supported browsers and applications. The GTK portal covers supported generic integrations. This setup has no Wayland screencast portal backend. Keep the service state and application flags local if a tool needs a custom launch procedure.

## Deployment strategy

Stow is useful for a large static tree. Chezmoi provides host templates and additional state management. This setup has three primary user symlinks and an optional launcher bridge. An explicit installer keeps the plan visible while preserving existing files, using an atomic replacement per path and recording rollback state. XDG configuration and state paths must be under the current home to keep deployment scoped to user files. The repo remains the source of the installed session, profile and portal links. A display manager’s generated system entry should point to the stable user launcher. [GNU Stow manual](https://www.gnu.org/software/stow/manual/stow.html) · [chezmoi design](https://github.com/twpayne/chezmoi/blob/master/assets/chezmoi.io/docs/user-guide/frequently-asked-questions/design.md)
