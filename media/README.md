# Screenshot gallery

Use the actual X11 desktop. The helper writes to `.local/gallery`, a private ignored directory. Disconnect extra monitors or keep every visible output free of private content.

For a baseline, run `./gallery before 5` in the existing session before logging out and hide the terminal. For the new desktop, stage a clean tag with dummy files and a shell prompt that omits the hostname and user directory. Run the command, then arrange the named view before the timer expires.

| View | Capture command | What to show |
| --- | --- | --- |
| Clean desktop | `./gallery desktop 5` | Signal wallpaper and bar |
| Tiled workspace | `./gallery workspace 5` | Two terminals with a demo code file and harmless command output |
| Launcher | `./gallery launcher 5` | Super+Space and a short search |
| Status controls | `./gallery status 5` | Click the status area or press Super+Alt+D |
| Terminal | `./gallery terminal 5` | Kitty theme on an example project |
| Notifications | `./gallery notification 5` | A neutral test notification |
| Scratch terminal | `./gallery scratch 5` | Super+grave on a clean tag |
| Files | `./gallery files 5` | Thunar with an example folder |

Review every image at full resolution. Remove anything with a personal filename, username, hostname, clipboard content, networks, notifications, browser tabs, or access tokens. Strip metadata with `magick INPUT.png -strip OUTPUT.png` if ImageMagick is installed. Add the reviewed output under `media/` intentionally and link it from the root README. Screen captures are ignored by default.
