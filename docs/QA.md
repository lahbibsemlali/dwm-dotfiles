# Validation record

## Baseline evidence

The working migration reached a real Ly login on X11 after reboot. The baseline OpenGL report showed direct, accelerated rendering on Intel UHD Graphics 620. User testing covered tap-to-click, suspend and resume, authentication prompts, display controls, browser audio, region screenshots, and both image and text clipboard history. The HDMI fix uses XRandR preferred modes. This is evidence for the migration baseline.

One previous dwm battery sample averaged 4.20 W over roughly four minutes. The reported post-migration desktop process RSS sum was 275.7 MiB. There is no matched pre-migration run with the same workload and peripherals. RSS sums may count shared memory more than once. These values are reference observations. Collect a paired comparison before attributing changes to the desktop.

## Repository checks

| Check | Procedure |
| --- | --- |
| Offline build and dependencies | `./build`, `./preflight`, official package manifest checked against local pacman metadata |
| Test fixture | `python3 tests/smoke.py -v` covers dry-run, legacy replacement, idempotence, rollback, conflict safety, wallpaper selection, HDMI command construction, palette contrast, and native dwm tile geometry |
| Config and syntax | `bash -n` for shell scripts, `rofi -rasi-validate .build/config/rofi.rasi`, and `desktop-file-validate` on the generated X11 session entry |
| Private data | Staged text and filenames reviewed for credentials, personal paths, private evidence and personal assets before committing |

## Live acceptance

The enhanced desktop requires a local X11 login for these checks. Run `./verify-live` after selecting the dwm session. Evidence remains under the user’s XDG state directory. A successful command verifies the correct running binary, display connection and status property, Dunst response, CopyQ response, the default audio volume query and an OpenGL report if Mesa tools are installed.

- [ ] Switch layouts and tags. Open two or more tiled terminals, move focus, reorder windows, and verify fullscreen and floating behavior.
- [ ] Open the scratch terminal with Super+grave, toggle away, then return. Verify the same shell is still open.
- [ ] Launch an app using Super+Space. Check application colors, labels, fonts, launcher focus and the interactive bar.
- [ ] Copy text, take a region capture and check both entries in Super+V. Press Escape to dismiss CopyQ.
- [ ] Send a test alert with `notify-send "Desktop check" "Dunst is active"`. Open history with Super+Shift+N.
- [ ] Confirm Fn volume, microphone and brightness controls, tap-to-click, TrackPoint, and backlight.
- [ ] Lock, suspend, wake, and unlock. Check a polkit prompt, headphone input/output, Wi-Fi and any Bluetooth peripherals you use.
- [ ] Connect HDMI. Confirm native resolution and independent tags. Test a second monitor’s workspace and window transfer. Dock and DisplayPort configurations require ARandR validation.
- [ ] Test a representative project in Neovim and a terminal, browser and video meeting screen share, plus OBS if installed.
- [ ] Reboot after the first successful login and verify the same session again.
- [ ] Capture the public-safe views from the gallery guide.

For comparable power readings, run `./sample-power 600` on battery with the same display brightness, refresh rate, power profile, peripherals and workload per run. `./capture` records display mode, renderer, services and process RSS in both sessions. Review the reports before publishing any values.
