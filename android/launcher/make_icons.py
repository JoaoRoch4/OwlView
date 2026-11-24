#!/usr/bin/env python3
"""Renders the launcher icon's layers into the Android resource folders.

The icon is an adaptive one (res/mipmap-anydpi/ic_launcher.xml): a plain
background colour (res/values/ic_launcher_background.xml), a foreground of
three frosted glass panels with the play mark, and a monochrome layer for
themed icons. The glass needs blur and grain, which a vector drawable can't
do, so the foreground is a PNG per density, rendered here from
foreground.svg.in. Each package gets its own colours (the user's request,
2026-11-24): the app red behind an ash front, .debug red all over, .relDbg
green; the last two go to res-debug/ and res-reldbg/, which android/build.gradle's debug
source set picks by qtmediaplayer.properties' debugRes (CMakeLists.txt).

Run it again after changing a palette or an SVG, and commit the PNGs:
    python3 android/launcher/make_icons.py
It needs rsvg-convert (Termux's librsvg, or Fedora's librsvg2-tools).
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from string import Template

HERE = Path(__file__).resolve().parent
ANDROID = HERE.parent

# The stack spans 54 of the layer's 108 units; launchers show only the middle
# 72 and mask it to about a 66 unit circle. At this scale the stack's corners
# sit inside that circle (31 units from the centre at most): a little bigger
# than on the canvas previews (0.72), so it holds its own among other icons.
SCALE = "0.78"

# The adaptive icon's 108 dp at each density.
DENSITIES = {"mdpi": 108, "hdpi": 162, "xhdpi": 216, "xxhdpi": 324, "xxxhdpi": 432}

# The dark ground's palette from the canvas (Vulkanic Ashes). bg is also the
# background layer's colour: the frost inside each panel is painted on it.
BASE = {
    "bg": "#131313",
    "f1": "#3e3e3e",
    "f2": "#1a1a1a",
    "frontEdge": "rgba(255,255,255,0.3)",
    "shadow": "rgba(2,2,2,0.85)",
    "play": "#ffffff",
    "g0a": "#5a4485",
    "g0b": "#47366d",
    "g3a": "#384589",
    "g3b": "#2d3b6a",
    "farGlass": "0.42",
    "glass": "0.28",
    "frontGlass": "0.26",
    "grain": "0.045",
    "edge": "#dde2f4",
    "lit": "#dde2f4",
    "sheen": "0.2",
    # The light comes from the top right: the glare on each panel's corner
    # there, the shade on its left side.
    "glare": "0.7",
    "glareMid": "0.22",
    "shade": "0.35",
    # Hairline scratches on every panel, brighter towards the light (the
    # user's request: "um pouquinho arranhada para parecer vidro mesmo").
    "scratch": "0.26",
    "scratchInk": "#ffffff",
}

# Each package's folder and what it changes (the user's choice, 2026-11-24:
# the red one became the app's). The app: the two panels behind rose to
# crimson (the hue of the app's errorColor), denser glass than the base
# palette's and a hint of red in the ash front. .debug: the front square red
# too, all of it. .relDbg: the app's, in green (teal to green).
RED_BEHIND = {
    "g0a": "#c24868",
    "g0b": "#9a3852",
    "g3a": "#c83c3c",
    "g3b": "#962e2e",
    "farGlass": "0.5",
    "glass": "0.36",
}
PACKAGES: dict[str, dict[str, str]] = {
    "res": {**RED_BEHIND, "f1": "#4c3434", "f2": "#1f1616"},
    "res-debug": {**RED_BEHIND, "f1": "#d04545", "f2": "#8e2626", "frontGlass": "0.66"},
    "res-reldbg": {
        "g0a": "#3aa894",
        "g0b": "#2c8676",
        "g3a": "#3aac5e",
        "g3b": "#2c8848",
        "farGlass": "0.5",
        "glass": "0.36",
        "f1": "#344c3c",
        "f2": "#161f1a",
    },
}

TERMUX_PREFIX = "/data/data/com.termux/files/usr"


def rsvg() -> tuple[str, dict[str, str]]:
    """rsvg-convert and the environment it runs in."""
    tool = shutil.which("rsvg-convert")
    if tool is None:
        sys.exit("make_icons: rsvg-convert not found (pkg install librsvg)")
    env = dict(os.environ)
    if tool.startswith(TERMUX_PREFIX) and not os.environ.get("PREFIX"):
        # Termux's binary seen from the Fedora container: its libraries.
        env["LD_LIBRARY_PATH"] = TERMUX_PREFIX + "/lib"
    return tool, env


def render(svg: str, size: int, out: Path) -> None:
    tool, env = rsvg()
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", suffix=".svg", delete=False) as f:
        f.write(svg)
        source = f.name
    try:
        subprocess.run(
            [tool, "-w", str(size), "-h", str(size), "-o", str(out), source],
            check=True,
            env=env,
        )
    finally:
        os.unlink(source)


def main() -> None:
    foreground = Template((HERE / "foreground.svg.in").read_text())
    monochrome = Template((HERE / "monochrome.svg.in").read_text())
    for folder, tint in PACKAGES.items():
        svg = foreground.substitute({**BASE, **tint, "scale": SCALE})
        for density, size in DENSITIES.items():
            out = ANDROID / folder / f"drawable-{density}" / "ic_launcher_foreground.png"
            render(svg, size, out)
            print(out.relative_to(ANDROID.parent))
    # Themed icons are the same for every package: only the alpha counts.
    svg = monochrome.substitute(scale=SCALE)
    for density, size in DENSITIES.items():
        out = ANDROID / "res" / f"drawable-{density}" / "ic_launcher_monochrome.png"
        render(svg, size, out)
        print(out.relative_to(ANDROID.parent))


if __name__ == "__main__":
    main()
