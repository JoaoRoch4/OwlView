#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The app on a virtual X11 screen of the phone's size (Xvfb, 720x1604, the
# app at Qt's scale 2, 360x802, as on the phone), with test media in a home
# of its own (media.sh), through a tour (tours/<name>.sh): taps, holds,
# swipes and keys by xdotool, the screen pictured at each step
# (ImageMagick's import). The user's request of 2026-11-18: the screens as
# the phone shows them, from GitHub Actions (.github/workflows/x11.yml);
# runs on any Linux with those tools.
#
#   .github/x11/run.sh <app binary> <tour> <output folder>
#
# The output folder gets NN-<step>.png for each shot and app.log; the run
# fails when the app is gone before the tour ends (a crash).
set -euo pipefail

app=$(realpath "$1")
tour=$2
out=$(realpath -m "$3")
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$out"

# A home of its own: the app's settings, lists and media start empty.
HOME=$(mktemp -d)
export HOME
export XDG_CONFIG_HOME=$HOME/.config XDG_DATA_HOME=$HOME/.local/share
# The runtime folder outside the home: the file browser lists the home.
XDG_RUNTIME_DIR=$(mktemp -d)
export XDG_CACHE_HOME=$HOME/.cache XDG_RUNTIME_DIR
chmod 700 "$XDG_RUNTIME_DIR"
"$here/media.sh" "$HOME"
# A tour's own media and settings, before the app starts (tours/<tour>.setup.sh).
if [ -x "$here/tours/$tour.setup.sh" ]; then
  "$here/tours/$tour.setup.sh" "$HOME"
fi

export DISPLAY=:99
Xvfb :99 -screen 0 720x1604x24 -nolisten tcp &
xvfb=$!
for _ in $(seq 100); do
  xdotool getdisplaygeometry >/dev/null 2>&1 && break
  sleep 0.1
done

# Mesa's software OpenGL: the runner has no GPU.
export QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=2 LIBGL_ALWAYS_SOFTWARE=1
"$app" --scratch -qwindowgeometry 360x802+0+0 >"$out/app.log" 2>&1 &
app_pid=$!
trap 'kill "$app_pid" "$xvfb" 2>/dev/null || true' EXIT
timeout 60 xdotool search --sync --onlyvisible --pid "$app_pid" >/dev/null
sleep 3  # Its first frames.

# What a tour calls. Coordinates are the screen's (720x1604), as on the
# phone's screenshots.
step=0
# The screen now, as NN-<name>.png.
shot() {
  step=$((step + 1))
  import -window root "$(printf '%s/%02d-%s.png' "$out" "$step" "$1")"
}
# A tap at x y, then a wait (seconds, 1 by default) for what it opens.
tap() {
  xdotool mousemove "$1" "$2" click 1
  sleep "${3:-1}"
}
# A hold at x y for some seconds (1 by default).
hold() {
  xdotool mousemove "$1" "$2" mousedown 1
  sleep "${3:-1}"
  xdotool mouseup 1
  sleep 1
}
# A swipe from x1 y1 to x2 y2, in ten steps.
swipe() {
  xdotool mousemove "$1" "$2" mousedown 1
  for i in $(seq 10); do
    xdotool mousemove "$(($1 + ($3 - $1) * i / 10))" "$(($2 + ($4 - $2) * i / 10))"
    sleep 0.03
  done
  xdotool mouseup 1
  sleep 1
}
# Keys (XF86Back is Android's Back: Qt's Key_Back).
key() {
  xdotool key "$@"
  sleep 1
}
# Typed text.
type_text() {
  xdotool type --delay 50 "$1"
  sleep 1
}

# shellcheck source=/dev/null
source "$here/tours/$tour.sh"

if ! kill -0 "$app_pid" 2>/dev/null; then
  echo "The app was gone before the tour ended; its log:" >&2
  tail -50 "$out/app.log" >&2
  exit 1
fi
# The app's own QML failing at run time (2026-11-20, the user's "atualize o
# build da nuvem junto", while Main.qml was split into components): no test
# loads Main.qml whole, and qmllint misses what only shows running, such as
# an anchor to an item that is no longer a sibling. Qt's notes (an image
# without a picture) pass. grep finds nothing in a clean run and exits 1,
# which pipefail and set -e turned into a silent failure of every clean run
# (2026-11-20 to 2026-11-22): "|| true" makes no match a pass.
errors=$({ grep -E 'qrc:/qt/qml/(MediaPlayer|MediaControls|Config)/[^ ]+\.qml:[0-9]+(:[0-9]+)?: (ReferenceError|TypeError|Error|.*Cannot anchor|.*Unable to assign|.*Cannot assign|.*Binding loop|.*is not a function|.*is not defined)' "$out/app.log" || true; } | sort | uniq -c)
if [ -n "$errors" ]; then
  echo "The app's QML failed at run time:" >&2
  echo "$errors" >&2
  exit 1
fi
echo "Tour $tour: $step pictures in $out"
