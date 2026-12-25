#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The OpenGL ES demo in an Android emulator (emulator.yml with cube=true; the
# user, 2026-12-25: "testa … no emulador do celular também"): opened as a
# person opens it, by a hold on the technical info's line, then turned and
# pinched with Android's own touches, by day and by night, and closed by Back.
# Writes into <out>: a picture of each step, the bridge's log and logcat.
#
#   .github/emulator/cube.sh <apk> <out>
set -euo pipefail

apk=$1
out=$2
mkdir -p "$out"
# shellcheck source=app.sh
. "$(dirname "$0")/app.sh"

adb wait-for-device
settle
use_app "$apk"
install_app "$apk"
adb logcat -c
adb logcat -v time > "$out/logcat.txt" 2>&1 &
logcat=$!
# With the log on, for the driver's own words.
adb shell am start -S -n "$pkg/$activity" --es devArgs --debug-bridge
wait_for_bridge
command '{"name":"log","args":{"state":"on"}}'
sleep 5

# touch <tap|hold> <objectName>
touch_item() {
  api -X POST -H 'Content-Type: application/json' -d "{\"objectName\":\"$2\"}" \
    "http://127.0.0.1:$port/debug/$1" | tee -a "$out/taps.txt"
  echo " $1 $2" >> "$out/taps.txt"
  sleep 2
}
tree() { api "http://127.0.0.1:$port/debug/tree"; }
shown() { tree | jq -e --arg name "$1" '[.items[] | select(.objectName == $name)] | length > 0' > /dev/null; }
# until_shown <objectName>
until_shown() {
  for _ in $(seq 1 20); do
    if shown "$1"; then return 0; fi
    sleep 1
  done
  tree > "$out/tree.json"
  echo "::error::$1 never showed"
  return 1
}

read -r width height < <(adb shell wm size | sed -n 's/.*: \([0-9]*\)x\([0-9]*\).*/\1 \2/p' | tail -n 1)
middle=$((height / 2))
command '{"name":"home","args":{"tab":"foryou"}}'
sleep 1
# The rail hides by itself after some seconds: a swipe from the left brings it.
for _ in 1 2 3; do
  if shown rail_info; then break; fi
  adb shell input swipe $((width * 15 / 100)) "$middle" $((width * 80 / 100)) "$middle" 200
  sleep 1
done
shot 00-home
until_shown rail_info
touch_item tap rail_info
until_shown infoCopyAll
shot 01-info
# The graphics are further down. The tree also holds what is on the screen but
# hidden by the list's edge, and a press there is under the window, which
# closes it (2026-12-25): the line counts only inside the list.
gl_line() {
  tree | jq -r '([.items[] | select(.objectName == "infoScroll")][0]) as $list
    | [.items[] | select((.objectName // "") | startswith("infoValue-"))
        | select((.text // "") | contains("OpenGL ES"))
        | select($list != null and .y > $list.y + 20 and .y + .h < $list.y + $list.h - 20)
        | "\(.objectName) \(.y)"][0] // ""'
}
# Twice in the same place: a list still gliding takes a hold only as a stop.
line=
found=
for _ in $(seq 1 15); do
  now=$(gl_line)
  if [ -n "$now" ] && [ "$now" = "$line" ]; then found=1; break; fi
  line=$now
  if [ -z "$line" ]; then
    adb shell input swipe $((width / 2)) $((height * 65 / 100)) $((width / 2)) $((height * 35 / 100)) 1000
  fi
  sleep 1
done
[ -n "$found" ] || { tree > "$out/tree.json"; echo "::error::no line says OpenGL ES"; exit 1; }
line=${line% *}
tree | jq -r '.items[] | select((.objectName // "") | startswith("infoValue-102")) | .text' | tee "$out/graphics.txt"
shot 01-line
touch_item hold "${line/infoValue/infoRow}"
until_shown cubeClose
sleep 12  # The debug build reads the place in some seconds.
shot 02-open

adb shell input swipe $((width * 3 / 10)) "$middle" $((width * 7 / 10)) $((middle + 80)) 250
sleep 1
shot 03-turned
# Two fingers: monkey's script is the one way adb has.
cat > pinch.txt << EOF
type= raw events
count= 1
speed= 1.0
start data >>
PinchZoom($((width * 45 / 100)),$middle,$((width * 20 / 100)),$middle,$((width * 55 / 100)),$middle,$((width * 80 / 100)),$middle,20)
EOF
adb push -q pinch.txt /sdcard/pinch.txt
adb shell monkey -p "$pkg" -f /sdcard/pinch.txt 1 > "$out/monkey.txt" 2>&1 || true
sleep 1
shot 04-pinched
touch_item tap cubePlace
sleep 12
shot 05-other-place
touch_item tap cubeMaterial
sleep 2
shot 06-stone

# What it costs: the app's frames while it plays.
adb shell dumpsys gfxinfo "$pkg" > "$out/gfxinfo.txt" || true
adb shell input keyevent KEYCODE_BACK
sleep 2
shot 07-back
failed=
if shown cubeClose; then
  echo "::error::Back didn't close the demo"
  failed=1
fi
if ! shown infoCopyAll; then
  echo "::error::Back closed the technical info too"
  failed=1
fi
api "http://127.0.0.1:$port/debug/log" > "$out/app-log.json" || true
kill "$logcat" || true
if grep -q 'cube: ' "$out/app-log.json"; then
  grep -o 'cube: [^"]*' "$out/app-log.json" | head -n 3
  echo "::error::the cube wasn't drawn"
  failed=1
fi
[ -z "$failed" ]
