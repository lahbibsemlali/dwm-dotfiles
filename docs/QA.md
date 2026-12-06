# Validation record

## Baseline evidence

The working migration reached a real Ly login on X11 after reboot. The baseline OpenGL report showed direct, accelerated rendering on Intel UHD Graphics 620. User testing covered tap-to-click, suspend and resume, authentication prompts, display controls, browser audio, region screenshots, and both image and text clipboard history. The HDMI fix uses XRandR preferred modes. This is evidence for the migration baseline.

One previous dwm battery sample averaged 4.20 W over roughly four minutes. Desktop process RSS summed to 275.7 MiB on the migration baseline and 311.3 MiB on the enhanced session with both monitors connected. RSS sums may count shared memory more than once. These were single observations under uncontrolled conditions. Collect a paired comparison before attributing changes to the desktop.

## December 6, 2026 follow-up

- Seven alternating launches of the deployed build and the candidate measured elapsed time from running `tests/xephyr` to EWMH window manager registration. The deployed build had a 475 ms median (311–558 ms). The candidate had a 485 ms median (315–492 ms). These timings include Xephyr startup and the runner's polling interval.
- Read-only checks on the deployed X11 session confirmed Intel direct rendering and TearFree. The Xorg startup log still records a missing legacy i965 indirect GLX driver and a software fallback for indirect GLX. The current session log had three non-fatal xsecurelock `BadWindow` messages and none of the previously recorded Fontconfig, compositor-detection, or clipboard-conversion warnings. No configuration change was justified by these messages.
- The user reported that the physical checks on the deployed build passed. The kernel journal also records previous `s2idle` entries and exits. The candidate was tested in Xephyr without triggering host locking or sleep.
- The candidate rendered color emoji in a dwm title, Kitty and Dunst in Xephyr. Kitty's fallback log identified Noto Color Emoji. Arabic glyphs appeared in the title, but dwm's Xft rendering lacks Arabic shaping and bidirectional ordering. Rofi accepted the updated theme and round-tripped an Arabic and emoji entry.
- The Arabic title follow-up uses Pango for joined letters and bidirectional ordering. The Xephyr regression checks that ordinary Arabic characters and the same text written as joined letterforms produce identical panel pixels.

## Repository checks

| Check | Procedure |
| --- | --- |
| Offline build and dependencies | `./build`, `./preflight`, official package manifest checked against local pacman metadata |
| Test fixture | `python3 tests/smoke.py -v` covers dry-run, legacy replacement, idempotence, rollback, conflict safety, wallpaper selection, HDMI command construction, palette contrast, native dwm tile geometry, status encoding, workspace assignment, and panel placement and click targets on simulated monitor geometries |
| Config and syntax | `bash -n` for shell scripts, `rofi -rasi-validate .build/config/rofi.rasi`, and `desktop-file-validate` on the generated X11 session entry |
| Private data | Staged text and filenames reviewed for credentials, personal paths, private evidence and personal assets before committing |

## Nested X11 test and rollback

From an X11 desktop, run `./rebuild` for an isolated build and the full test suite. To run the steps individually, work in the **isolated candidate checkout**:

```bash
./build
python3 tests/smoke.py -v
./tests/check-x11
```

The runner uses a free display, private X authority and temporary XDG directories. It starts only the candidate dwm and checks its window-manager registration. The X11 suite checks resource fallbacks, in-place restart, and layout retention using XTEST keys. Pass a foreground test command after `./tests/xephyr` to use the nested environment. Use test doubles for commands that access real audio, backlight, power or shared services. The production `session` launcher is for regular login.

If Xephyr is missing, the user can install it with `sudo pacman -Syu --needed xorg-server-xephyr`.

`./rebuild --apply` saves an artifact checkpoint before replacing the binaries and configs. Record the source revision before moving it forward. To make the entire checkpoint manually, save any uncommitted changes and run:

```bash
umask 077
checkpoint=$(mktemp -d "${XDG_STATE_HOME:-$HOME/.local/state}/dwm-dotfiles/pre-deploy.XXXXXX")
git rev-parse HEAD > "$checkpoint/revision"
mkdir "$checkpoint/artifacts"
cp -a .build/dwm .build/dwm-xkb .build/dwm-display-watch .build/config "$checkpoint/artifacts/"
printf '%s\n' "$checkpoint"
```

For one change, use `git revert <commit>` in the checkout containing it and rebuild and retest the reverted candidate before publishing. To restore the entire deployment from its checkpoint, revert the deployed source commits newest first. From the live checkout, restore the matched artifacts without restarting:

```bash
bash -e -c '
    for artifact in dwm dwm-xkb dwm-display-watch config/dunstrc config/kitty.conf config/rofi.rasi; do
        staged=$(mktemp ".build/$artifact.restore.XXXXXX")
        cp -p -- "$1/artifacts/$artifact" "$staged"
        mv -fT -- "$staged" ".build/$artifact"
    done
' bash "$checkpoint"
```

The restored binaries load on the next normal dwm login.

## Live acceptance

The enhanced desktop passed its first local `./verify-live` check. The correct binary ran in an active X11 session. The built-in panel ran at 1920×1080 at 60.01 Hz, with the HDMI display extended to the right at 2560×1440 at 59.95 Hz. Intel UHD Graphics 620 showed direct rendering and Mesa acceleration. Dunst and CopyQ responded, and PipeWire reported the default playback volume. The status property exposed a separator encoding issue that was fixed and tested with a simulated X11 status writer. The live check after that change is pending. Evidence remains under the user’s XDG state directory.

- [ ] Switch layouts and tags. Open two or more tiled terminals, move focus, reorder windows, and verify fullscreen and floating behavior.
- [x] Open, hide and reopen the scratch terminal with Super+grave. Verified by the user in the enhanced session.
- [x] Open desktop controls with Super+Alt+D. Verified by the user in the enhanced session.
- [ ] Launch an app using Super+Space. Check application colors, labels, fonts, launcher focus and the interactive bar.
- [x] Open the project picker with Super+Alt+Enter and select a repository. The user confirmed it opened the selected project.
- [ ] Use Super+W to select an open window on another workspace and on the Dell. Check that each window gains focus and stays on its display.
- [ ] Check the centered clock and right-side pills on both displays. Click network, Bluetooth, volume, settings and power to verify their menus. Scroll on volume and confirm the output level changes.
- [ ] Copy text, take a region capture and check both entries in Super+V. Press Escape to dismiss CopyQ.
- [ ] Send a test alert with `notify-send "Desktop check" "Dunst is active"`. Open history with Super+Shift+N.
- [ ] Confirm Fn volume, microphone and brightness controls, tap-to-click, TrackPoint, and backlight.
- [ ] Check tap-to-click again after a suspend and resume that re-adds the touchpad in the Xorg log.
- [ ] Lock, suspend, wake, and unlock. Check a polkit prompt, headphone input/output, Wi-Fi and any Bluetooth peripherals you use.
- [x] Verify extended HDMI at native resolution.
- [ ] With the terminal on 1 and browser on 2, connect HDMI. The Dell should show workspace 3 if it is free. Press Super+3 from the laptop to focus the Dell. Unplug the display with a window on 3 and check that the window is available on workspace 3 on the laptop.
- [ ] Test a representative project in Neovim and a terminal, browser and video meeting screen share, plus OBS if installed.
- [ ] Reboot after the first successful login and verify the same session again.
- [ ] Capture the public-safe views from the gallery guide.

For comparable power readings, run `./sample-power 600` on battery with the same display brightness, refresh rate, power profile, peripherals and workload per run. `./capture` records display mode, renderer, services and process RSS in both sessions. Review the reports before publishing any values.
