#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""The swipes' flashes in the emulator's recording (emulator.yml).

Reads the recording at 30 frames a second, each frame's mean brightness,
and for each swipe in swipes.txt counts the frames, in the 2.5 s after it,
darker than both what was on screen before the swipe and what settled
after it: the frame that "pisca" (the user, 2026-12-20). Writes
flashes.txt (a line per swipe and the total) and, per swipe, a strip of
its frames (swipe-NN.png).

    flashes.py <out folder>
"""

import subprocess
import sys
from pathlib import Path

FPS = 30
WIDTH, HEIGHT = 36, 80  # Small: only the brightness counts.
WINDOW = 2.5  # Seconds after a swipe that may flash.
DIP = 12  # Brightness below both sides that counts as a flash.


def brightness(video: Path) -> list[float]:
    raw = subprocess.run(
        ["ffmpeg", "-v", "error", "-i", str(video), "-vf",
         f"fps={FPS},scale={WIDTH}:{HEIGHT},format=gray", "-f", "rawvideo",
         "-"], check=True, capture_output=True).stdout
    size = WIDTH * HEIGHT
    return [sum(raw[i:i + size]) / size for i in range(0, len(raw), size)]


def main() -> int:
    out = Path(sys.argv[1])
    video = out / "swipes.mp4"
    swipes = [line.split() for line in
              (out / "swipes.txt").read_text().splitlines() if line.strip()]
    frames = brightness(video)
    lines: list[str] = []
    total = 0
    for number, (at, kind) in enumerate(swipes, start=1):
        first = int(float(at) * FPS)
        before = frames[max(0, first - 5):first] or [0.0]
        after = frames[first + int(3.0 * FPS):first + int(3.5 * FPS)] or [0.0]
        floor = min(sum(before) / len(before), sum(after) / len(after))
        window = frames[first:first + int(WINDOW * FPS)]
        dark = [i for i, value in enumerate(window) if value < floor - DIP]
        total += len(dark)
        lines.append(
            f"swipe {number:02d} {kind:8s} at {float(at):6.2f} s: "
            f"before {sum(before) / len(before):5.1f}, after "
            f"{sum(after) / len(after):5.1f}, lowest "
            f"{min(window, default=0):5.1f}, flash frames {len(dark)}")
        subprocess.run(
            ["ffmpeg", "-v", "error", "-y", "-ss", f"{max(0.0, float(at) - 0.2):.2f}",
             "-t", "1.6", "-i", str(video), "-vf",
             "fps=10,scale=180:-1,tile=16x1", "-frames:v", "1",
             str(out / f"swipe-{number:02d}.png")], check=False)
    lines.append(f"total flash frames: {total} over {len(swipes)} swipes")
    (out / "flashes.txt").write_text("\n".join(lines) + "\n")
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
