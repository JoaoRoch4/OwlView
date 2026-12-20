#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The app on a virtual X11 screen of the phone's size (Xvfb, 720x1604, the
# app at Qt's scale 2, 360x802, as on the phone), with test media in a home
# of its own (media.sh), through a tour (tours/<name>.sh): taps, holds,
# swipes and keys by xdotool, the screen pictured at each step
# (ImageMagick's import). The user's request of 2026-11-18: the screens as
# the phone shows them, from GitHub Actions (.github/workflows/x11.yml);
# runs on any Linux with those tools. With SCREEN=wayland (the user,
# 2026-12-12: "Testa no wayland") the same tour runs on Wayland instead:
# sway on its headless backend at the same size, scale 2 (the app's own
# Wayland platform, as on a KDE Plasma Wayland desktop), touched through
# wlinput.py (a pointer and a keyboard held open: sway's headless seat has
# none) and pictured by grim.
#
#   [SCREEN=wayland] .github/x11/run.sh <app binary> <tour> <output folder>
#
# The output folder gets NN-<step>.png for each shot and app.log; the run
# fails when the app is gone before the tour ends (a crash). With PERF=1
# (x11.yml's perf input; the user, 2026-12-20: "compila a versao de linux e
# faz um perf") perf records the app through the tour, and the folder gets
# perf-dsos.txt (each library's share), perf-self.txt (each function's own
# time), perf-children.txt (with what it calls), perf-app.txt (the app's
# binary alone, in shares of its own time: Mesa's software GL and FFmpeg's
# software decoding take most of the runner's, and the phone has neither)
# and perf-threads.txt (each thread's share).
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
# The app's log on (info), into its own file under the data folder, which
# goes into the artifact at the end: the thumbnails' "thumbs: upload ..." and
# "thumbs: ktx2 ..." lines (the ASTC thumbnails plan, 2026-12-20). A tour's
# setup that writes the settings replaces it (readme's, in Portuguese).
mkdir -p "$XDG_CONFIG_HOME/Rocha"
printf '[prefs]\nlogLevel=info\n' >"$XDG_CONFIG_HOME/Rocha/MediaPlayer Scratch.conf"
# A tour's own media and settings, before the app starts (tours/<tour>.setup.sh).
if [ -x "$here/tours/$tour.setup.sh" ]; then
  "$here/tours/$tour.setup.sh" "$HOME"
fi

# perf on the app, from its start to the tour's end (PERF=1): the CPU's
# clock, as a VM's runner has no hardware counters, at 199 Hz, with call
# chains from DWARF (the app is built without frame pointers). The whole
# system (-a), from before the app starts, and the reports keep the app's
# pid: attached with -p, perf missed the threads the app made while it
# attached (the KTX2 encoder's, 13 s of work and no sample, 2026-12-20).
# The data stays out of the output folder: only the reports go in.
perf_data=$XDG_RUNTIME_DIR/perf.data
perf_pid=
start_perf() {
  [ "${PERF:-0}" = 1 ] || return 0
  perf record -a -e cpu-clock -F 199 --call-graph dwarf,4096 \
    -o "$perf_data" >"$out/perf-record.log" 2>&1 &
  perf_pid=$!
  sleep 2  # Its events open before the app starts.
}
# Ends the recording (perf writes its data on SIGINT) and reports it.
stop_perf() {
  [ -n "$perf_pid" ] || return 0
  kill -INT "$perf_pid" 2>/dev/null || true
  wait "$perf_pid" || true
  perf_pid=
  local report=(perf report -i "$perf_data" --stdio -g none --pid "$app_pid"
    --percentage relative)
  "${report[@]}" --no-children --sort dso --percent-limit 0.1 \
    >"$out/perf-dsos.txt" 2>"$out/perf-report.log" || true
  "${report[@]}" --no-children --sort dso,symbol --percent-limit 0.3 \
    >"$out/perf-self.txt" 2>>"$out/perf-report.log" || true
  "${report[@]}" --no-children --dsos "$(basename "$app")" \
    --percentage relative --sort symbol --percent-limit 0.2 \
    >"$out/perf-app.txt" 2>>"$out/perf-report.log" || true
  "${report[@]}" --children --sort symbol --percent-limit 1 \
    >"$out/perf-children.txt" 2>>"$out/perf-report.log" || true
  "${report[@]}" --no-children --sort comm --percent-limit 0.1 \
    >"$out/perf-threads.txt" 2>>"$out/perf-report.log" || true
}

screen=${SCREEN:-x11}
if [ "$screen" = wayland ]; then
  # Sway alone, no bar nor borders, the output at the phone's pixels and
  # scale 2 (the app's window then 360x802, as Qt's scale 2 gives on X11).
  cat >"$XDG_RUNTIME_DIR/sway.conf" <<'CONF'
output HEADLESS-1 resolution 720x1604 scale 2
default_border none
xwayland disable
seat * hide_cursor 100
CONF
  WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 \
    sway -c "$XDG_RUNTIME_DIR/sway.conf" >"$out/sway.log" 2>&1 &
  compositor=$!
  for _ in $(seq 100); do
    ls "$XDG_RUNTIME_DIR"/wayland-* >/dev/null 2>&1 && break
    sleep 0.1
  done
  WAYLAND_DISPLAY=$(basename "$(ls "$XDG_RUNTIME_DIR"/wayland-? | head -1)")
  export WAYLAND_DISPLAY
  xkbcli compile-keymap --layout us >"$XDG_RUNTIME_DIR/keymap.xkb"
  mkfifo "$XDG_RUNTIME_DIR/input"
  python3 -I "$here/wlinput.py" "$XDG_RUNTIME_DIR/keymap.xkb" \
    <"$XDG_RUNTIME_DIR/input" >"$out/wlinput.log" 2>&1 &
  input=$!
  exec 3>"$XDG_RUNTIME_DIR/input"
  export QT_QPA_PLATFORM=wayland LIBGL_ALWAYS_SOFTWARE=1
  start_perf
  "$app" --scratch >"$out/app.log" 2>&1 &
  app_pid=$!
  trap 'exec 3>&-; kill "$app_pid" "$input" "$compositor" $perf_pid 2>/dev/null || true' EXIT
  # The app's window mapped: sway's tree holds a window of its pid.
  for _ in $(seq 600); do
    swaymsg -s "$(ls "$XDG_RUNTIME_DIR"/sway-ipc.*.sock)" -t get_tree 2>/dev/null \
      | grep -q "\"pid\": $app_pid," && break
    sleep 0.1
  done
else
  export DISPLAY=:99
  Xvfb :99 -screen 0 720x1604x24 -nolisten tcp &
  xvfb=$!
  for _ in $(seq 100); do
    xdotool getdisplaygeometry >/dev/null 2>&1 && break
    sleep 0.1
  done

  # Mesa's software OpenGL: the runner has no GPU.
  export QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=2 LIBGL_ALWAYS_SOFTWARE=1
  start_perf
  "$app" --scratch -qwindowgeometry 360x802+0+0 >"$out/app.log" 2>&1 &
  app_pid=$!
  trap 'kill "$app_pid" "$xvfb" $perf_pid 2>/dev/null || true' EXIT
  timeout 60 xdotool search --sync --onlyvisible --pid "$app_pid" >/dev/null
fi
sleep 3  # Its first frames.

# What a tour calls. Coordinates are the screen's (720x1604), as on the
# phone's screenshots; on Wayland, wlinput.py's commands (each answered by
# a line in its log once sent).
step=0
# The screen now, as NN-<name>.png.
shot() {
  step=$((step + 1))
  local file
  file=$(printf '%s/%02d-%s.png' "$out" "$step" "$1")
  if [ "$screen" = wayland ]; then
    grim "$file"
  else
    import -window root "$file"
  fi
  shot_file=$file
}
# A tour's check: the band WxH+X+Y the same in two pictures (shot_file of
# each), or the run fails once the tour ends, naming what. The same with
# ImageMagick's fuzz: fewer than one pixel in a thousand differ (a still
# picture gives none; the X's and the bar's icons, some 1500).
mismatches=""
expect_same() {
  local differ pixels
  differ=$(compare -metric AE -fuzz 15% "$1[$3]" "$2[$3]" null: 2>&1 || true)
  pixels=$(echo "$3" | awk -Fx '{split($2, h, "+"); print $1 * h[1]}')
  if ! awk -v d="${differ%% *}" -v p="$pixels" 'BEGIN { exit !(d + 0 < p / 1000) }'; then
    echo "Tour check failed: $4 ($differ of $pixels pixels differ in $3)" >&2
    mismatches="$mismatches $4;"
  fi
}
# The pointer to x y, the button down and up (Wayland and X11 alike).
point_move() {
  if [ "$screen" = wayland ]; then echo "move $1 $2" >&3; else xdotool mousemove "$1" "$2"; fi
}
point_down() {
  if [ "$screen" = wayland ]; then echo down >&3; else xdotool mousedown 1; fi
}
point_up() {
  if [ "$screen" = wayland ]; then echo up >&3; else xdotool mouseup 1; fi
}
# A tap at x y, then a wait (seconds, 1 by default) for what it opens.
tap() {
  point_move "$1" "$2"
  point_down
  point_up
  sleep "${3:-1}"
}
# A hold at x y for some seconds (1 by default).
hold() {
  point_move "$1" "$2"
  point_down
  sleep "${3:-1}"
  point_up
  sleep 1
}
# A swipe from x1 y1 to x2 y2, in ten steps.
swipe() {
  point_move "$1" "$2"
  point_down
  for i in $(seq 10); do
    point_move "$(($1 + ($3 - $1) * i / 10))" "$(($2 + ($4 - $2) * i / 10))"
    sleep 0.03
  done
  point_up
  sleep 1
}
# Keys by X11's names (XF86Back is Android's Back: Qt's Key_Back).
key() {
  local name
  if [ "$screen" = wayland ]; then
    for name in "$@"; do
      [ "$name" = XF86Back ] && name=Back
      echo "key $name" >&3
    done
  else
    xdotool key "$@"
  fi
  sleep 1
}
# Typed text.
type_text() {
  if [ "$screen" = wayland ]; then
    echo "type $1" >&3
  else
    xdotool type --delay 50 "$1"
  fi
  sleep 1
}

# shellcheck source=/dev/null
source "$here/tours/$tour.sh"
stop_perf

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
errors=$({ grep -E 'qrc:/qt/qml/(Ui|MediaControls|Config)/[^ ]+\.qml:[0-9]+(:[0-9]+)?: (ReferenceError|TypeError|Error|.*Cannot anchor|.*Unable to assign|.*Cannot assign|.*Binding loop|.*is not a function|.*is not defined)' "$out/app.log" || true; } | sort | uniq -c)
if [ -n "$errors" ]; then
  echo "The app's QML failed at run time:" >&2
  echo "$errors" >&2
  exit 1
fi
if [ -n "$mismatches" ]; then
  echo "The tour's checks failed:$mismatches" >&2
  exit 1
fi
# The app's own log files (the log level above), for the thumbnails' lines.
find "$XDG_DATA_HOME" -path '*/logs/*' -type f -exec cp {} "$out/" \; 2>/dev/null || true
echo "Tour $tour: $step pictures in $out"
