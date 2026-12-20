# dwm-dotfiles

A personal Arch Linux and X11 desktop built around dwm 6.8. It keeps the window manager small and puts desktop controls behind a handful of mnemonic shortcuts. The visual theme pairs a charcoal background and muted slate with teal focus indicators, Noto Sans for UI, and JetBrains Mono Nerd Font for code.

## Desktop preview

The bundled [Signal wallpaper](assets/signal.png) is original to this project. Actual desktop screenshots belong in the [gallery](media/README.md) after capture in the X11 session and a privacy review.

## Features and stack

| Area | Components and behavior |
| --- | --- |
| Windows | dwm 6.8, six-pixel gaps around and between tiled windows, tile/float/monocle layouts, fullscreen, a scratch terminal, one numbered workspace set across displays |
| Displays and input | Xorg, XRandR, libinput, ARandR, automatic HDMI extension for laptops with a compatible layout |
| Panel and launcher | Native Tokyo Night bar with grouped workspaces, a centered clock, and network, Bluetooth, volume, battery, and session controls. Matching Rofi menus for apps, windows and projects. |
| Terminal and apps | Kitty with a desktop theme layered on the user’s config, Firefox or the installed Brave Origin, Thunar, Adwaita dark for GTK, GTK styling for compatible Qt apps |
| Clipboard and capture | CopyQ history for text and images within the session, maim region captures with xclip, optional OBS |
| Notifications and locking | Tokyo Night Dunst notifications with volume and brightness meters, history and Do Not Disturb. XSecureLock with xss-lock and logind, and KDE polkit authentication. |
| Hardware controls | PipeWire and WirePlumber, Pavucontrol, NetworkManager, BlueZ and Blueman, brightnessctl, playerctl |
| Optional | Manual night light with Gammastep and a minimal Picom profile for testing VSync |

The reference machine is a ThinkPad X1 Carbon Gen 6 with an Intel Core i5-8250U, Intel UHD Graphics 620, and a 1920×1080 internal panel at about 60 Hz. An HDMI Dell U2722D runs at 2560×1440 and about 60 Hz. The default profile uses 96 DPI and a US keyboard layout. The ThinkPad profile selects 120 DPI, English and Arabic layout groups, tap-to-click, and the matching sysfs devices.

## Install on Arch Linux

Read the package manifest before installing. Run the following from the checkout in Bash. Install the optional packages you plan to use from [packages-optional.txt](packages-optional.txt).

```bash
mapfile -t packages < packages-arch.txt
sudo pacman -Syu --needed "${packages[@]}"
./build
./preflight --no-portal
./install --dry-run
./install --apply
./preflight
```

Use `--profile dell-pro-14-plus` (or `--profile thinkpad-x1c6`) on both installer calls to select a hardware profile. The published manifest uses official Arch packages and is self-contained—no separate dotfiles repository is required. There are no AUR prerequisites. The build compiles the vendored release and the local X11 helpers.

From a local TTY, test the session using `startx "$HOME/.local/bin/dwm-session" -- :1`. Prefer testing after closing any other active graphical session. Exit dwm with **Super+Shift+Q**. For Ly or another display manager that reads X11 session entries, generate one with `./install --desktop-entry`. Save and inspect it before installing it as `/usr/share/xsessions/dwm-dotfiles.desktop` with mode 0644. The installer handles only user files. Configure your chosen login manager, NetworkManager and, if needed, Bluetooth using the usual Arch service setup. Read the service and network guidance before switching a working system over. [Arch display manager documentation](https://wiki.archlinux.org/title/Display_manager) · [Arch NetworkManager documentation](https://wiki.archlinux.org/title/NetworkManager) · [Arch Bluetooth documentation](https://wiki.archlinux.org/title/Bluetooth)

If an existing display manager already points to a user-owned X11 launcher, add `--legacy-session /absolute/path/to/launcher` to the preview and apply commands. This replaces that file with a link and backs up the previous launcher. Keep the checkout at a stable path, or rerun deployment from its new location before ending your session.

## Keyboard shortcuts

| Action | Keys |
| --- | --- |
| Launch apps, open a terminal, or pick a Git project | Super+Space, Super+Enter, Super+Alt+Enter |
| Find and focus an open window across workspaces | Super+W |
| Open browser or files | Super+B or Super+E |
| Toggle the scratch terminal | Super+grave (the key usually left of 1) |
| Open the shared scratch tag or send a window there | Super+S or Super+Shift+S |
| View tags, move and follow, or combine tag views | Super+1–0, Super+Shift+1–0, Super+Ctrl+1–0 |
| Focus, reorder, or promote a window | Super+J/K or arrows, Super+Shift+J/K, Super+Shift+Enter |
| Tile, float, monocle, or fullscreen | Super+T, Super+M, Super+F, Super+Shift+F |
| Focus monitors or send a window to another monitor | Super+comma/slash, or add Shift |
| Clipboard or emoji | Super+V or Super+period |
| Screenshot or OBS | Print or Super+Print, Super+Shift+Print |
| Desktop controls | Super+Alt+D or click the settings icon |
| Notifications, night light, or wallpaper | Super+Shift+N, Super+Alt+L, Super+Shift+W |
| Lock, session menu, or exit | Ctrl+Alt+L, Super+Shift+E, Super+Shift+Q |
| Full shortcut list | Super+H |

You can drag with **Super+left mouse**, resize with **Super+right mouse**, and click a tag to select it. The scratch terminal lives on tag 0 of the current monitor. Leave that tag empty until you open the scratch terminal if you want it to spawn automatically. On a multiple-layout profile, **Super+Shift+Space** toggles the input layout, with **Alt+Shift** also available.

Use **Super+W** to search open windows by application or title. Pressing **Enter** focuses the selected window on its current workspace and display. **Esc** cancels.

The primary screen keeps workspaces 1 and 2 for the terminal and browser. Each attached display takes one free workspace, starting with 3. Its bar shows the assigned number and displays tag 0 only when you open the scratch terminal there. **Super+number** focuses the screen that owns that workspace. On disconnect, windows return to the primary screen with their workspace numbers. A display connected when every workspace is in use falls back to dwm’s per-monitor tag controls.

The network, Bluetooth, volume, and power pills open their own menus. Scroll on the volume pill to adjust output and right-click it to toggle mute. The panel layout is inspired by the [dwm-titus Quickshell panel](https://github.com/ChrisTitusTech/dwm-titus/blob/main/config/quickshell/panel/DwmPanel.qml).

## Customize and rebuild

| Path | Purpose |
| --- | --- |
| `vendor/dwm/` and `patches/` | Upstream release and local layout and workspace patches |
| `config.h` and `wm-actions.h` | Layouts, rules, bindings, and window commands |
| `bar.h` | Panel layout, drawing and click targets |
| `theme/` | Shared palette, launcher, terminal, notifications and optional compositor |
| `bin/` and `session` | Desktop controls, status bar, display hotplug and session startup |
| `profiles/` | Opt-in hardware presets |
| `install`, `rebuild`, and `packages-*.txt` | User deployment, checked rebuilds, and package manifests |
| `docs/`, `tests/`, and `media/` | Design decisions, validation and gallery |

Change dwm, Rofi and Dunst colors in `theme/palette.json`. Kitty's palette is in `theme/kitty.conf`. Keep [the keybind guide](docs/KEYBINDS.md) in sync when editing `config.h`. [Tokyo Night for Kitty](https://github.com/folke/tokyonight.nvim/blob/main/extras/kitty/tokyonight_night.conf)

Run `./rebuild` from an X11 session to build in a temporary checkout and run the smoke and Xephyr tests. Run `./rebuild --apply` from the checkout installed as `dwm-session` to publish a passing build and save its preceding artifacts. Changes to binaries, Dunst and session scripts are fully loaded at your next normal login. [Test and rollback procedure](docs/QA.md#nested-x11-test-and-rollback)

For a local dwm appearance override, add entries to `~/.Xresources`:

```text
dwm.gaps: 8
dwm.font: JetBrainsMono Nerd Font:size=10
dwm.selected.border: #7AA2F7
```

`dwm.gaps` accepts 0–48 pixels. Font overrides accept 6–64 pt via `size` or 6–96 px via `pixelsize`. Color groups are `normal`, `selected`, `bar`, `panel`, `idle`, `urgent`, `active`, and `clock`. Each accepts `foreground`, `background`, and `border` in `#RRGGBB` format. Press **Super+Shift+R** to re-execute the running dwm build with the new settings and retain open windows, tags and layouts. Single tags remember their layouts independently. Each monitor shares one layout state for its combined-tag views.

Put overrides in `~/.config/dwm/host.sh` under the active XDG config directory. This local file is loaded after the profile and stays outside the repo.

```bash
DWM_DPI=120
DWM_PROJECTS_DIR="$HOME/Projects"
DWM_WALLPAPER_DIR="$HOME/Pictures/Wallpapers"
# DWM_BROWSER=firefox
# DWM_COMPOSITOR=1
```

The launcher can read a local `~/.config/dwm/nvim-shortcuts.txt`. If it is absent and Neovim is installed, **Super+Alt+N** opens Neovim’s help index. Kitty uses the standalone desktop config built from `theme/kitty.conf` (with optional overrides in `~/.config/dwm/kitty.local.conf`), so it does not depend on any external Kitty dotfiles.

The installer links the terminal theme and two-line zsh prompt under your XDG config directory’s `dwm/` folder. To use the theme when starting Kitty directly, add `globinclude ../dwm/kitty.conf` at the end of your Kitty config. To use the prompt in zsh, source `${XDG_CONFIG_HOME:-$HOME/.config}/dwm/prompt.zsh` from your interactive startup file after your other prompt settings. The first line uses Nerd Font segments for the current folder and Git branch. The command line starts with a violet marker that shows the exit code in red when a command fails.

The project picker lists Git repositories and worktrees under `DWM_PROJECTS_DIR`, including projects inside one level of organization folders. It defaults to `~/Projects`. Type part of a project name and press **Enter** to open Kitty in that project. Press **Esc** to dismiss the picker.

### Add a patch safely

1. Use an isolated Git worktree. Copy `vendor/dwm` to a temporary directory and apply `patches/series` in order with `patch --forward --fuzz=0 -p1`.
2. Copy the patched source, make one change, and create a unified diff with paths such as `a/dwm.c` and `b/dwm.c`. Add it to `patches/` and append its name to `patches/series`.
3. Run `./rebuild`. Resolve rejected hunks in the temporary source and regenerate the patch. Commit one validated change at a time. Publish from the installed checkout only after Xephyr passes.

When updating dwm, verify the new release against the upstream checksum, refresh `vendor/dwm` and the release record, and run the same patch and nested tests before switching your daily session. [dwm upstream checksums](https://dl.suckless.org/dwm/sha256sums.txt)

## Troubleshoot and roll back

- `./verify-live` checks the running binary, XRandR, status bar, Dunst, CopyQ and default audio device. Session logs and diagnostics are private in `~/.local/state/dwm-desktop/` or your configured XDG state directory.
- If login fails, use a TTY such as **Ctrl+Alt+F3** and inspect the latest session log and `~/.local/share/xorg/`. `./preflight` checks packages and the GTK portal link.
- A supported HDMI display is placed to the right at its preferred mode. Use ARandR for docks, DisplayPort or custom placement. The built-in automation preserves manual arrangements until the topology changes.
- The ThinkPad profile enables tap-to-click at login and when Xorg reconnects the touchpad. To check the active setting, run `xinput list-props "$DWM_TOUCHPAD" | grep 'libinput Tapping Enabled'` in that session. The current value should be `1`.
- If night light is unavailable, check Gammastep installation and driver gamma support. Start with the compositor off. If you see tearing, test the optional Picom profile with `DWM_COMPOSITOR=1`, then check video playback and suspend again.
- For a previous installation, run `./install --rollback /path/to/checkpoint` using the path printed by the installer. Rollback restores prior files or symlink targets and removes the new links created by that transaction. An independently edited target stops rollback so your edit is preserved. Log out and back in to resume using the restored launcher. A fresh install can be unregistered by removing its system session entry, if you created one.
- X11 clients that can access your display can observe inputs and other windows. Keep Xorg’s default local-only access, avoid `xhost +`, and use a separate login or display for untrusted GUI applications. Clipboard history is held under the session runtime directory and cleared on logout. [Xorg security model](https://wiki.archlinux.org/title/Xorg#Security)

## Credits and license

This repository’s configuration, code and original wallpaper use the [MIT license](LICENSE). Vendored dwm retains the suckless project’s [upstream license and contributor notices](vendor/dwm/LICENSE). The system applications, fonts and icon themes are packaged separately and retain their own licenses. Research and inspiration are linked in [the design notes](docs/DESIGN.md). The [validation record](docs/QA.md) distinguishes baseline checks from checks on this release.
