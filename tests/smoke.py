import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time
import unittest


ROOT = Path(__file__).resolve().parent.parent


class DesktopTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="dwm-test-")
        self.addCleanup(temp.cleanup)
        self.temp = Path(temp.name)
        self.home = self.temp / "test home"
        self.home.mkdir()

    def run_command(self, command, *args, expect=0, env=None):
        result = subprocess.run(
            [ROOT / command, *args], env=env, text=True, capture_output=True, check=False
        )
        self.assertEqual(result.returncode, expect, result.stdout + result.stderr)
        return result.stdout + result.stderr

    def checkpoint(self):
        return next((self.home / ".local/state/dwm-dotfiles").glob("install-*"))

    def test_install_preview_idempotence_and_restore(self):
        legacy = self.home / "old session"
        legacy.write_text("old executable")
        legacy.chmod(0o700)
        portal = self.home / ".config/xdg-desktop-portal/dwm-portals.conf"
        portal.parent.mkdir(parents=True)
        portal.symlink_to("previous.conf")
        launcher = self.home / ".local/bin/dwm-session"
        profile = self.home / ".config/dwm/profile.sh"
        kitty = self.home / ".config/dwm/kitty.conf"
        prompt = self.home / ".config/dwm/prompt.zsh"
        options = ["--home", self.home, "--legacy-session", legacy, "--profile", "thinkpad-x1c6"]

        self.assertIn("Back up and link", self.run_command("install", *options))
        self.assertFalse((self.home / ".local").exists())
        self.assertFalse(profile.exists())
        self.run_command("install", "--apply", *options)
        self.assertEqual(launcher.resolve(), ROOT / "session")
        self.assertEqual(legacy.resolve(), ROOT / "session")
        self.assertEqual(portal.resolve(), ROOT / "dwm-portals.conf")
        self.assertEqual(profile.resolve(), ROOT / "profiles/thinkpad-x1c6.sh")
        self.assertEqual(kitty.resolve(), ROOT / ".build/config/kitty.conf")
        self.assertEqual(prompt.resolve(), ROOT / "theme/prompt.zsh")
        checkpoint = self.checkpoint()
        self.assertEqual(checkpoint.stat().st_mode & 0o777, 0o700)
        self.assertIn("already current", self.run_command("install", "--apply", *options))

        for _ in range(2):
            self.run_command("install", "--home", self.home, "--rollback", checkpoint)
            self.assertFalse(launcher.is_symlink())
            self.assertFalse(profile.is_symlink())
            self.assertFalse(kitty.is_symlink())
            self.assertFalse(prompt.is_symlink())
            self.assertEqual(os.readlink(portal), "previous.conf")
            self.assertEqual(legacy.read_text(), "old executable")
            self.assertEqual(legacy.stat().st_mode & 0o777, 0o700)

    def test_generic_install_preserves_changed_target(self):
        self.run_command("install", "--apply", "--home", self.home)
        self.assertFalse((self.home / ".config/dwm/profile.sh").exists())
        launcher = self.home / ".local/bin/dwm-session"
        launcher.unlink()
        launcher.write_text("user change")
        result = self.run_command(
            "install", "--rollback", self.checkpoint(), "--home", self.home, expect=1
        )
        self.assertIn("this path has changed", result)
        self.assertEqual(launcher.read_text(), "user change")
        self.assertTrue((self.home / ".config/xdg-desktop-portal/dwm-portals.conf").is_symlink())

    def test_install_refuses_dir_and_escaping_link(self):
        launcher = self.home / ".local/bin/dwm-session"
        launcher.mkdir(parents=True)
        self.assertIn("must be a file", self.run_command("install", "--home", self.home, expect=1))
        launcher.rmdir()
        launcher.parent.rmdir()
        launcher.parent.symlink_to(self.temp, target_is_directory=True)
        self.assertIn("inside the selected home",
                      self.run_command("install", "--home", self.home, expect=1))

    def test_wallpaper_changes_and_handles_spaces(self):
        photos = self.temp / "wallpapers"
        photos.mkdir()
        choices = [photos / "one space.png", photos / "two space.jpg"]
        for path in choices:
            path.touch()
        env = self.stub("feh", 'printf "%s\\n" "$@" > "$_TEST_LOG"\n')
        env.update(DWM_WALLPAPER_DIR=str(photos), XDG_STATE_HOME=str(self.temp))
        selected = []
        for _ in range(3):
            self.run_command("bin/dwm-action", "wallpaper", env=env)
            selected.append(Path(self.log.read_text().splitlines()[-1]))
        self.assertEqual(set(selected), set(choices))
        self.assertEqual(selected[0], selected[2])

    def test_project_picker_opens_selected_worktree(self):
        projects = self.temp / "projects"
        direct = projects / "example"
        worktree = projects / "group" / "example worktree"
        (direct / ".git").mkdir(parents=True)
        worktree.mkdir(parents=True)
        (worktree / ".git").write_text(f"gitdir: {direct / '.git'}\n")
        (projects / "notes").mkdir()

        self.stub("rofi", 'cat > "$_TEST_MENU"\nprintf "1\\n"\n')
        env = self.stub("kitty", 'printf "%s\\n" "$@" > "$_TEST_LOG"\n')
        menu = self.temp / "menu"
        env.update(DWM_PROJECTS_DIR=str(projects), _TEST_MENU=str(menu))
        self.run_command("bin/dwm-action", "project-terminal", env=env)
        self.assertEqual(menu.read_text().splitlines(), ["example", "group/example worktree"])
        self.assertEqual(self.log.read_text().splitlines()[-2:], ["--directory", str(worktree)])

    def test_project_picker_escape_keeps_terminal_closed(self):
        projects = self.temp / "projects"
        (projects / "example" / ".git").mkdir(parents=True)
        self.stub("rofi", "cat >/dev/null\nexit 1\n")
        env = self.stub("kitty", "exit 99\n")
        env["DWM_PROJECTS_DIR"] = str(projects)
        self.run_command("bin/dwm-action", "project-terminal", env=env)

    def test_window_picker_uses_rofi_window_mode(self):
        env = self.stub("rofi", 'printf "%s\\n" "$@" > "$_TEST_LOG"\n')
        self.run_command("bin/dwm-action", "windows", env=env)
        self.assertEqual(self.log.read_text().splitlines()[:6], [
            "-theme", str(ROOT / ".build/config/rofi.rasi"), "-show", "window",
            "-matching", "fuzzy",
        ])

    def test_launcher_targets_active_monitor_instead_of_xinerama_index(self):
        env = self.stub("rofi", 'printf "%s\\n" "$@" > "$_TEST_LOG"\n')
        self.run_command("bin/dwm-action", "launcher", "0", env=env)
        self.assertEqual(self.log.read_text().splitlines(), [
            "-theme", str(ROOT / ".build/config/rofi.rasi"), "-m", "-5", "-show", "drun",
        ])

    def test_shortcut_picker_reads_the_markdown_keybinds(self):
        env = self.stub("rofi", 'cat > "$_TEST_LOG"\n')
        self.run_command("bin/dwm-action", "help", env=env)
        lines = self.log.read_text().splitlines()
        self.assertIn("Super + Shift + R      Restart dwm and reload Xresources", lines)
        self.assertIn("Super + H              This list", lines)
        self.assertFalse(any(line.startswith(("#", "```")) for line in lines))

    def test_saved_wifi_picker_selects_wifi_by_uuid(self):
        self.stub("nmcli", """case "$*" in
    *" connection show") printf '%s\n' \
        '11111111-1111-1111-1111-111111111111:802-11-wireless:Office:guest' \
        '22222222-2222-2222-2222-222222222222:802-3-ethernet:Wired' \
        '33333333-3333-3333-3333-333333333333:802-11-wireless:Guest' ;;
    *) printf '%s\n' "$*" > "$_TEST_LOG" ;;
esac
""")
        env = self.stub("rofi", 'cat > "$_TEST_MENU"\nif [ "$_TEST_CANCEL" = yes ]; then exit 1; fi\nprintf "1\\n"\n')
        menu = self.temp / "wifi-menu"
        env.update(_TEST_MENU=str(menu), _TEST_CANCEL="yes")
        self.run_command("bin/dwm-action", "wifi-profiles", env=env)
        self.assertFalse(self.log.exists())
        env["_TEST_CANCEL"] = "no"
        self.run_command("bin/dwm-action", "wifi-profiles", env=env)
        self.assertEqual(menu.read_text().splitlines(), ["Office:guest", "Guest"])
        self.assertEqual(self.log.read_text().strip(),
                         "--wait 15 connection up uuid 33333333-3333-3333-3333-333333333333")

    def test_volume_feedback_passes_percentage_to_dunst(self):
        self.stub("wpctl", 'if [ "$1" = get-volume ]; then printf "Volume: 0.65\\n"; fi\n')
        env = self.stub("notify-send", 'printf "%s\\n" "$@" > "$_TEST_LOG"\n')
        self.run_command("bin/dwm-action", "volume-up", env=env)
        self.assertEqual(self.log.read_text().splitlines()[-3:], ["-h", "int:value:65", "Volume 65%"])

    @unittest.skipUnless(shutil.which("zsh"), "zsh is not installed")
    def test_zsh_prompt_preserves_branch_and_status(self):
        repo = self.temp / "prompt-demo"
        repo.mkdir()
        branch = "feature%F{red}"
        subprocess.run(["git", "init", "-q", "-b", branch, repo], check=True)
        result = subprocess.run(
            ["zsh", "-fic", 'source "$1"; cd -- "$2"; vcs_info; print -rP -- "$PROMPT"; '
             'false; print -rP -- "$PROMPT"; cd ..; vcs_info; print -rP -- "$PROMPT"',
             "--", ROOT / "theme/prompt.zsh", repo],
            env=dict(os.environ, TERM="xterm-256color"), check=True, text=True, capture_output=True,
        )
        lines = re.sub(r"\x1b\[[0-9;]*m", "", result.stdout).splitlines()
        self.assertEqual(len(lines), 6)
        self.assertTrue(lines[0].endswith(f"prompt-demo    {branch} "))
        self.assertEqual(lines[1], "╰─❯ ")
        self.assertEqual(lines[3], "╰─ 1 ❯ ")
        self.assertTrue(lines[4].endswith(" "))
        self.assertNotIn("", lines[4])

    def test_hdmi_extension_reuses_preferred_modes_and_caches_topology(self):
        env = self.stub("xrandr", '''if [ "$1" = --current ]; then
    printf '%s\\n' 'eDP-1 connected primary 1920x1080' 'HDMI-1 connected 1920x1080' 'HDMI-2 disconnected'
else
    printf '%s\\n' "$*" >> "$_TEST_LOG"
fi
''')
        env["DWM_DISPLAY_STATE"] = str(self.temp / "topology")
        for _ in range(2):
            self.run_command("bin/dwm-displays", "--hotplug", env=env)
        args = self.log.read_text().splitlines()
        self.assertEqual(len(args), 1)
        self.assertIn("--output HDMI-1 --auto --preferred --right-of eDP-1", args[0])
        self.assertIn("--output HDMI-2 --off", args[0])

    def test_displays_aligns_mixed_resolutions_supports_dp_and_presets(self):
        wp_log = self.temp / "wp.log"
        self.stub("dwm-action", 'printf "%s\\n" "$*" >> "$_TEST_WP"\n')
        env = self.stub("xrandr", '''if [ "$1" = --current ]; then
    printf '%s\\n' \
        'eDP-1 connected primary 1920x1200+0+0' \
        '   1920x1200     60.00*+' \
        'HDMI-1 connected 2560x1440+1920+0' \
        '   2560x1440     59.95*+' \
        'DP-1 disconnected'
else
    printf '%s\\n' "$*" >> "$_TEST_LOG"
fi
''')
        env.update(DWM_DISPLAY_STATE=str(self.temp / "topology"), _TEST_WP=str(wp_log))

        self.run_command("bin/dwm-displays", "right", env=env)
        self.run_command("bin/dwm-displays", "above", env=env)
        self.run_command("bin/dwm-displays", "external-only", env=env)
        self.run_command("bin/dwm-displays", "laptop-only", env=env)

        calls = self.log.read_text().splitlines()
        self.assertIn("--output eDP-1 --auto --primary --pos 0x240", calls[0])
        self.assertIn("--output HDMI-1 --auto --preferred --pos 1920x0", calls[0])
        self.assertIn("--output DP-1 --off", calls[0])
        self.assertIn("--output eDP-1 --auto --primary --pos 320x1440", calls[1])
        self.assertIn("--output HDMI-1 --auto --preferred --pos 0x0", calls[1])
        self.assertIn("--output eDP-1 --off --output HDMI-1 --auto --preferred --primary --pos 0x0", calls[2])
        self.assertIn("--output eDP-1 --auto --primary --pos 0x0 --output HDMI-1 --off", calls[3])
        self.assertEqual(wp_log.read_text().splitlines(), ["wallpaper-restore"] * 4)

        env = self.stub("xrandr", '''if [ "$1" = --current ]; then
    printf '%s\\n' \
        'eDP-1 connected primary 1920x1200+0+0' \
        '   1920x1200     60.00*+' \
        'DP-1 connected' \
        '   2560x1440     60.00 +'
else
    printf '%s\\n' "$*" >> "$_TEST_LOG"
fi
''')
        env.update(DWM_DISPLAY_STATE=str(self.temp / "dp-topology"), _TEST_WP=str(wp_log))
        self.run_command("bin/dwm-displays", "--hotplug", env=env)
        dp_call = self.log.read_text().splitlines()[-1]
        self.assertIn("--output DP-1 --auto --preferred --pos 1920x0", dp_call)

    def test_display_menu_invokes_dwm_displays_preset(self):
        self.stub("dwm-displays", 'printf "%s\\n" "$@" > "$_TEST_LOG"\n')
        self.stub("notify-send", "exit 0\n")
        env = self.stub("rofi", 'printf "Extend above\\n"\n')
        self.run_command("bin/dwm-action", "displays", env=env)
        self.assertEqual(self.log.read_text().strip(), "above")

    def test_status_uses_ascii_for_x11_string(self):
        self.stub("wpctl", 'printf "Volume: 0.65\\n"\n')
        self.stub("dunstctl", 'printf "false\\n"\n')
        self.stub("dwm-xkb", "exit 1\n")
        env = self.stub("xsetroot", 'printf "%s" "$2" > "$_TEST_LOG"\nexit 1\n')
        battery = self.temp / "battery"
        battery.mkdir()
        (battery / "capacity").write_text("91\n")
        (battery / "status").write_text("Charging\n")
        env["DWM_BATTERY_SYSFS"] = str(battery)
        env["DWM_BACKLIGHT_DEVICE"] = "no-such-dwm-test-backlight"
        env["DWM_CAFFEINE_FILE"] = str(self.temp / "no-caffeine")
        env["MITS_DATA"] = str(self.temp / "no-mits.json")
        self.run_command("bin/dwm-status", expect=1, env=env)
        status = self.log.read_bytes()
        self.assertTrue(status.isascii())
        self.assertIn(b"|VOL 65%|AC 91%|", status)
        self.assertTrue(status.endswith(b"|"))

    def test_status_includes_keyboard_layout_and_refreshes_on_toggle(self):
        layout = self.temp / "layout"
        layout.write_text("EN\n")
        self.stub("wpctl", 'printf "Volume: 0.50\\n"\n')
        self.stub("dunstctl", 'printf "false\\n"\n')
        self.stub("dwm-xkb", '''case "$1" in
    get) cat "$_TEST_LAYOUT" ;;
    toggle) printf 'AR\\n' > "$_TEST_LAYOUT" ;;
    *) exit 1 ;;
esac
''')
        env = self.stub("xsetroot", 'printf "%s\\n" "$2" >> "$_TEST_LOG"\n')
        refresh = self.temp / "status.fifo"
        os.mkfifo(refresh)
        env.update(DWM_STATUS_REFRESH=str(refresh), _TEST_LAYOUT=str(layout),
                   DWM_BATTERY_SYSFS=str(self.temp / "no-battery"),
                   DWM_BACKLIGHT_DEVICE="no-such-dwm-test-backlight",
                   DWM_CAFFEINE_FILE=str(self.temp / "no-caffeine"),
                   MITS_DATA=str(self.temp / "no-mits.json"))

        def expect_status(text):
            deadline = time.monotonic() + 2
            while time.monotonic() < deadline:
                if self.log.exists() and text in self.log.read_text():
                    return
                time.sleep(0.02)
            self.fail(f"Status did not show {text} within two seconds")

        with subprocess.Popen([ROOT / "bin/dwm-status"], env=env) as status:
            try:
                expect_status("|EN\n")
                self.run_command("bin/dwm-action", "layout", env=env)
                expect_status("|AR\n")
            finally:
                status.terminate()
                status.wait(timeout=2)

    def test_status_shows_mic_mute_dnd_and_mits_progress(self):
        today = time.strftime("%Y-%m-%d")
        mits_file = self.temp / "mits.json"
        mits_file.write_text(json.dumps({
            "tasks": [
                {"is_mit": True, "done": True, "completed_at": today},
                {"is_mit": True, "done": False, "completed_at": None},
                {"is_mit": True, "done": False, "completed_at": None},
            ],
            "archive": [],
        }))
        paused = self.temp / "paused"
        paused.write_text("true\n")
        self.stub("wpctl", '''if [ "$2" = "@DEFAULT_AUDIO_SOURCE@" ]; then
    printf "Volume: 1.00 [MUTED]\\n"
else
    printf "Volume: 0.60\\n"
fi
''')
        self.stub("dunstctl", '''case "$1" in
    is-paused) cat "$_TEST_PAUSED" ;;
    set-paused) printf 'false\\n' > "$_TEST_PAUSED" ;;
esac
''')
        self.stub("dwm-xkb", 'printf "EN\\n"\n')
        env = self.stub("xsetroot", 'printf "%s\\n" "$2" >> "$_TEST_LOG"\n')
        refresh = self.temp / "status.fifo"
        os.mkfifo(refresh)
        env.update(DWM_STATUS_REFRESH=str(refresh), _TEST_PAUSED=str(paused),
                   DWM_BATTERY_SYSFS=str(self.temp / "no-battery"),
                   DWM_BACKLIGHT_DEVICE="no-such-dwm-test-backlight",
                   DWM_CAFFEINE_FILE=str(self.temp / "no-caffeine"),
                   MITS_DATA=str(mits_file))

        def expect_status(text):
            deadline = time.monotonic() + 2
            while time.monotonic() < deadline:
                if self.log.exists() and text in self.log.read_text():
                    return
                time.sleep(0.02)
            self.fail(f"Status did not show {text} within two seconds")

        with subprocess.Popen([ROOT / "bin/dwm-status"], env=env) as status:
            try:
                expect_status("|EN|MIC,DND|1/3\n")
                self.run_command("bin/dwm-action", "dnd-toggle", env=env)
                expect_status("|EN|MIC|1/3\n")
            finally:
                status.terminate()
                status.wait(timeout=2)

    def test_bluetooth_picker_connects_and_disconnects_paired_devices(self):
        self.stub("bluetoothctl", '''case "$*" in
    "show") printf 'Controller 00:11:22:33:44:55\\n\\tPowered: yes\\n' ;;
    "devices Connected") printf 'Device AA:BB:CC:DD:EE:01 Sony WH-1000XM5\\n' ;;
    "devices Paired")
        printf 'Device AA:BB:CC:DD:EE:01 Sony WH-1000XM5\\n'
        printf 'Device AA:BB:CC:DD:EE:02 Keychron K2\\n' ;;
    *) printf '%s\\n' "$*" > "$_TEST_LOG" ;;
esac
''')
        self.stub("notify-send", "exit 0\n")
        env = self.stub("rofi", 'cat > "$_TEST_MENU"\nprintf "%s\\n" "$_TEST_CHOICE"\n')
        menu = self.temp / "bt-menu"
        env.update(_TEST_MENU=str(menu), _TEST_CHOICE="0")
        self.run_command("bin/dwm-action", "bluetooth", env=env)
        self.assertEqual(menu.read_text().splitlines(), [
            "● Sony WH-1000XM5 (Connected)",
            "○ Keychron K2",
            "Power off Bluetooth",
            "Open Bluetooth manager",
        ])
        self.assertEqual(self.log.read_text().strip(), "disconnect AA:BB:CC:DD:EE:01")

        env["_TEST_CHOICE"] = "1"
        self.run_command("bin/dwm-action", "bluetooth", env=env)
        self.assertEqual(self.log.read_text().strip(), "connect AA:BB:CC:DD:EE:02")

    def test_mits_action_launches_floating_kitty(self):
        fake_mits = self.temp / "mits"
        fake_mits.write_text("#!/bin/sh\nexit 0\n")
        fake_mits.chmod(0o700)
        env = self.stub("kitty", 'printf "%s\\n" "$@" > "$_TEST_LOG"\n')
        env["DWM_MITS_CMD"] = str(fake_mits)
        self.run_command("bin/dwm-action", "mits", env=env)
        args = self.log.read_text().splitlines()
        self.assertIn("--class", args)
        self.assertEqual(args[args.index("--class") + 1], "dwm-mits")
        self.assertEqual(args[-1], str(fake_mits))

    def test_install_supports_dell_pro_14_plus_profile(self):
        self.run_command("install", "--apply", "--home", self.home, "--profile", "dell-pro-14-plus")
        profile = self.home / ".config/dwm/profile.sh"
        self.assertEqual(profile.resolve(), ROOT / "profiles/dell-pro-14-plus.sh")

    def test_terminal_ignores_external_kitty_config(self):
        external = self.home / ".config/kitty/kitty.conf"
        external.parent.mkdir(parents=True)
        external.write_text("font_size 99\n")
        env = self.stub("kitty", 'printf "%s\\n" "$@" > "$_TEST_LOG"\n')
        env["XDG_CONFIG_HOME"] = str(self.home / ".config")
        self.run_command("bin/dwm-action", "terminal", env=env)
        args = self.log.read_text().splitlines()
        self.assertEqual(args, ["--config", str(ROOT / ".build/config/kitty.conf")])

        local_override = self.home / ".config/dwm/kitty.local.conf"
        local_override.parent.mkdir(parents=True)
        local_override.write_text("font_size 13\n")
        self.run_command("bin/dwm-action", "terminal", env=env)
        args = self.log.read_text().splitlines()
        self.assertEqual(args, [
            "--config", str(ROOT / ".build/config/kitty.conf"),
            "--config", str(local_override),
        ])

    def test_caffeine_toggles_xset_and_updates_status(self):
        caffeine_file = self.temp / "caffeine"
        xset_log = self.temp / "xset.log"
        self.stub("wpctl", 'printf "Volume: 0.50\\n"\n')
        self.stub("dunstctl", 'printf "false\\n"\n')
        self.stub("dwm-xkb", 'printf "EN\\n"\n')
        self.stub("notify-send", "exit 0\n")
        self.stub("xset", 'printf "%s\\n" "$*" >> "$_TEST_XSET"\n')
        env = self.stub("xsetroot", 'printf "%s\\n" "$2" >> "$_TEST_LOG"\n')
        refresh = self.temp / "status.fifo"
        os.mkfifo(refresh)
        env.update(DWM_STATUS_REFRESH=str(refresh), DWM_CAFFEINE_FILE=str(caffeine_file),
                   _TEST_XSET=str(xset_log),
                   DWM_BATTERY_SYSFS=str(self.temp / "no-battery"),
                   DWM_BACKLIGHT_DEVICE="no-such-dwm-test-backlight",
                   MITS_DATA=str(self.temp / "no-mits.json"))

        def expect_status(text):
            deadline = time.monotonic() + 2
            while time.monotonic() < deadline:
                if self.log.exists() and text in self.log.read_text():
                    return
                time.sleep(0.02)
            self.fail(f"Status did not show {text} within two seconds")

        with subprocess.Popen([ROOT / "bin/dwm-status"], env=env) as status:
            try:
                expect_status("|EN\n")
                self.run_command("bin/dwm-action", "caffeine", env=env)
                self.assertTrue(caffeine_file.exists())
                expect_status("|EN|CAF\n")
                self.assertIn("s off -dpms", xset_log.read_text().splitlines())
                self.run_command("bin/dwm-action", "caffeine", env=env)
                self.assertFalse(caffeine_file.exists())
                self.assertIn("s 300 0", xset_log.read_text().splitlines())
            finally:
                status.terminate()
                status.wait(timeout=2)

    def test_mits_add_captures_today_and_inbox_tasks(self):
        fake_mits = self.temp / "mits"
        fake_mits.write_text('#!/bin/sh\nprintf "%s\\n" "$@" > "$_TEST_MITS_LOG"\nprintf "added\\n"\n')
        fake_mits.chmod(0o700)
        mits_log = self.temp / "mits.log"
        self.stub("notify-send", "exit 0\n")
        env = self.stub("rofi", 'printf "%s\\n" "$_TEST_INPUT"\n')
        env.update(DWM_MITS_CMD=str(fake_mits), _TEST_MITS_LOG=str(mits_log),
                   _TEST_INPUT="read 2 hizb *")
        self.run_command("bin/dwm-action", "mits-add", env=env)
        self.assertEqual(mits_log.read_text().splitlines(), ["today", "read 2 hizb *"])

        env["_TEST_INPUT"] = "inbox: buy cables"
        self.run_command("bin/dwm-action", "mits-add", env=env)
        self.assertEqual(mits_log.read_text().splitlines(), ["inbox: buy cables"])

    def test_volume_action_refreshes_status_before_periodic_poll(self):
        volume = self.temp / "volume"
        volume.write_text("0.65\n")
        self.stub("wpctl", '''case "$1" in
    get-volume) printf 'Volume: '; cat "$_TEST_VOLUME" ;;
    set-volume) printf '0.70\\n' > "$_TEST_VOLUME" ;;
    *) exit 1 ;;
esac
''')
        self.stub("notify-send", "exit 0\n")
        env = self.stub("xsetroot", 'printf "%s\\n" "$2" >> "$_TEST_LOG"\n')
        refresh = self.temp / "status.fifo"
        os.mkfifo(refresh)
        env.update(DWM_STATUS_REFRESH=str(refresh), _TEST_VOLUME=str(volume),
                   DWM_BATTERY_SYSFS=str(self.temp / "no-battery"))

        def expect_status(text):
            deadline = time.monotonic() + 2
            while time.monotonic() < deadline:
                if self.log.exists() and text in self.log.read_text():
                    return
                time.sleep(0.02)
            self.fail(f"Status did not show {text} within two seconds")

        with subprocess.Popen([ROOT / "bin/dwm-status"], env=env) as status:
            try:
                expect_status("|VOL 65%|")
                self.run_command("bin/dwm-action", "volume-up", env=env)
                expect_status("|VOL 70%|")
            finally:
                status.terminate()
                status.wait(timeout=2)

    def test_external_workspace_attachment_and_panel(self):
        source = self.temp / "dwm-source"
        shutil.copytree(ROOT / "vendor/dwm", source)
        for name in (ROOT / "patches/series").read_text().splitlines():
            with (ROOT / "patches" / name).open() as patch:
                subprocess.run(["patch", "-s", "--fuzz=0", "-p1"], cwd=source, stdin=patch, check=True)
        subprocess.run(["python3", ROOT / "theme/render.py", source], check=True)
        for name in ("config.h", "wm-actions.h", "bar.h", "resources.h", "restart.h", "pertag.h", "swallow.h"):
            shutil.copyfile(ROOT / name, source / name)
        test = self.temp / "test-workspaces"
        shaping_libraries = ["pangocairo", "pangoft2", "cairo-xlib", "x11-xcb", "xcb", "xcb-res"]
        shaping_cflags = subprocess.check_output(["pkg-config", "--cflags", *shaping_libraries], text=True).split()
        shaping_ldflags = subprocess.check_output(["pkg-config", "--libs", *shaping_libraries], text=True).split()
        stubs = ["XineramaIsActive", "XineramaQueryScreens", "XQueryPointer",
                 "XUnmapWindow", "XDestroyWindow", "XGetWMHints", "drw_fontset_getwidth"]
        subprocess.run([
            "cc", "-std=c99", "-Wno-deprecated-declarations", "-D_DEFAULT_SOURCE",
            "-DXINERAMA", '-DVERSION="6.8"',
            "-I", source, "-I/usr/include/freetype2", *shaping_cflags, "-o", test,
            ROOT / "tests/workspaces.c", source / "drw.c", source / "util.c",
            *(f"-Wl,--wrap={stub}" for stub in stubs),
            "-lX11", "-lXinerama", "-lfontconfig", "-lXft", *shaping_ldflags,
        ], check=True)
        subprocess.run([test], check=True)

    def stub(self, name, body):
        scripts = self.temp / "commands"
        scripts.mkdir(exist_ok=True)
        tool = scripts / name
        tool.write_text("#!/bin/sh\n" + body)
        tool.chmod(0o700)
        self.log = self.temp / "command.log"
        return dict(os.environ, PATH=f"{scripts}:{os.environ['PATH']}",
                    DWM_DESKTOP=str(ROOT), _TEST_LOG=str(self.log))

    def test_palette_contrast(self):
        palette = json.loads((ROOT / "theme/palette.json").read_text())

        def luminance(color):
            channels = [int(color[offset:offset + 2], 16) / 255 for offset in (1, 3, 5)]
            linear = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in channels]
            return sum(channel * weight for channel, weight in zip(linear, (0.2126, 0.7152, 0.0722)))

        for fg, bg in (("foreground", "background"), ("accent_ink", "accent"),
                       ("muted", "surface"), ("danger", "background"),
                       ("popup_foreground", "popup_background"), ("popup_muted", "popup_surface"),
                       ("popup_accent_ink", "popup_accent"), ("popup_danger", "popup_danger_surface"),
                       ("popup_lavender", "popup_background")):
            dark, light = sorted(luminance(palette[key]) for key in (fg, bg))
            with self.subTest(foreground=fg, background=bg):
                self.assertGreaterEqual((light + 0.05) / (dark + 0.05), 4.5)

    def test_smart_gap_geometry(self):
        source = self.temp / "dwm.c"
        shutil.copyfile(ROOT / "vendor/dwm/dwm.c", source)
        with (ROOT / "patches/smart-gaps.patch").open() as patch:
            subprocess.run(["patch", "-s", "-p1"], cwd=self.temp, stdin=patch, check=True)
        tile = source.read_text().split("\nvoid\ntile(", 1)[1].split("\nvoid\n", 1)[0]
        fixture = self.temp / "geometry.c"
        fixture.write_text("""\
#include <assert.h>
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define HEIGHT(c) ((c)->h + 2 * (c)->bw)
static const unsigned int borderpx = 1;
static const int gappx = 6;
typedef struct Client {
    int x, y, w, h, bw;
    struct Client *next;
} Client;
typedef struct { int wx, wy, ww, wh, nmaster; float mfact; Client *clients; } Monitor;
static Client *nexttiled(Client *client) { return client; }
static void resize(Client *c, int x, int y, int w, int h, int unused) {
    (void)unused;
    c->x = x; c->y = y; c->w = w; c->h = h;
}
void tile(""" + tile + """
int main(void) {
    Client a = {.bw = 1}, b = {.bw = 1}, c = {.bw = 1};
    Monitor m = {.wx = 1920, .wy = 25, .ww = 2560, .wh = 1415,
                 .nmaster = 1, .mfact = 0.57f, .clients = &a};
    tile(&m);
    assert(a.x == m.wx + gappx && a.y == m.wy + gappx);
    assert(a.w + 2 * a.bw == m.ww - 2 * gappx && HEIGHT(&a) == m.wh - 2 * gappx);
    a.next = &b;
    b.next = &c;
    tile(&m);
    assert(a.x == m.wx + 6 && a.y == m.wy + 6);
    assert(b.x == a.x + a.w + 2 + 6 && b.y == a.y);
    assert(c.x == b.x && c.y == b.y + HEIGHT(&b) + 6);
    assert(c.x + c.w + 2 + 6 == m.wx + m.ww);
    assert(c.y + HEIGHT(&c) + 6 == m.wy + m.wh);
    m.nmaster = 0;
    tile(&m);
    assert(a.x == b.x && b.x == c.x && a.w + 2 == m.ww - 12);
}
""")
        test = self.temp / "test-geometry"
        subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                        "-o", test, fixture], check=True)
        subprocess.run([test], check=True)


if __name__ == "__main__":
    unittest.main()
