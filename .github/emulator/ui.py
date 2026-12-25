#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Android's own screens in the emulator, by what they say (uiautomator).

    ui.py tap <regex> [seconds]     taps the first thing that says it
    ui.py read <regex> [seconds]    prints what matched
    ui.py list                      every text on the screen

It waits for it, 20 s by default, and scrolls a list down while it isn't
there; what the screen said instead goes to stderr.
"""

from __future__ import annotations

import re
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

BOUNDS = re.compile(r"\[(-?\d+),(-?\d+)\]\[(-?\d+),(-?\d+)\]")


def adb(*words: str) -> str:
    done = subprocess.run(["adb", *words], capture_output=True, text=True, check=False)
    return done.stdout + done.stderr if words[:2] == ("shell", "uiautomator") else done.stdout


def screen() -> list[tuple[str, tuple[int, int, int, int], bool]]:
    """What is on the screen: its text, its place, whether it scrolls."""
    adb("shell", "rm", "-f", "/sdcard/ui.xml")  # Never the last screen's.
    said = adb("shell", "uiautomator", "dump", "/sdcard/ui.xml")
    if "dumped to" not in said:
        print(f"uiautomator: {said.strip()}", file=sys.stderr)
        return []
    try:
        root = ET.fromstring(adb("exec-out", "cat", "/sdcard/ui.xml"))
    except ET.ParseError:
        return []  # The screen moved meanwhile.
    found: list[tuple[str, tuple[int, int, int, int], bool]] = []
    for node in root.iter("node"):
        place = BOUNDS.fullmatch(node.get("bounds", ""))
        if place is None:
            continue
        left, top, right, bottom = (int(each) for each in place.groups())
        said = node.get("text") or node.get("content-desc") or ""
        found.append((said, (left, top, right, bottom), node.get("scrollable") == "true"))
    return found


def wait_for(wanted: str, seconds: float) -> tuple[str, tuple[int, int, int, int]]:
    end = time.monotonic() + seconds
    said: list[str] = []
    still: list[str] | None = None
    while True:
        items = screen()
        for text, place, _ in items:
            match = re.search(wanted, text, re.IGNORECASE)
            if match:
                return match.group(0), place
        said = [text for text, _, _ in items if text]
        if time.monotonic() > end:
            break
        lists = [place for _, place, scrolls in items if scrolls]
        # Only a screen that stands still is one to scroll.
        if lists and said == still:
            left, top, right, bottom = max(lists, key=lambda p: (p[2] - p[0]) * (p[3] - p[1]))
            x, high = (left + right) // 2, bottom - top
            adb("shell", "input", "swipe", str(x), str(bottom - high // 5), str(x), str(top + high * 2 // 5), "400")
        still = said
        time.sleep(1)
    print(f"nothing says /{wanted}/; the screen says: {said}", file=sys.stderr)
    raise SystemExit(1)


def main() -> None:
    match sys.argv[1:]:
        case ["list"]:
            for text, place, _ in screen():
                if text:
                    print(place, text)
        case ["tap" | "read" as what, wanted, *rest]:
            said, (left, top, right, bottom) = wait_for(wanted, float(rest[0]) if rest else 20)
            print(said)
            if what == "tap":
                adb("shell", "input", "tap", str((left + right) // 2), str((top + bottom) // 2))
        case _:
            print(__doc__, file=sys.stderr)
            raise SystemExit(2)


if __name__ == "__main__":
    main()
