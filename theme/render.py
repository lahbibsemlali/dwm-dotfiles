#!/usr/bin/env python3
"""Render app themes from the shared palette into a build directory."""

import json
import re
import sys
from pathlib import Path

source = Path(__file__).resolve().parent
output = Path(sys.argv[1])
palette = json.loads((source / "palette.json").read_text())
for name, color in palette.items():
    if not re.fullmatch(r"[a-z_]+", name) or not re.fullmatch(r"#[A-Fa-f0-9]{6}", color):
        raise SystemExit(f"Invalid theme token: {name}")

output.mkdir(parents=True, exist_ok=True)
for name in ("rofi.rasi", "dunstrc", "kitty.conf"):
    template = (source / name).read_text()
    (output / name).write_text(re.sub(r"@([a-z_]+)@", lambda token: palette[token[1]], template))

definitions = [f'#define DWM_{name.upper()} "{color}"' for name, color in palette.items()]
(output / "palette.h").write_text("\n".join(definitions) + "\n")
