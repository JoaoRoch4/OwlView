#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The app in an Android emulator (emulator.yml; the user, 2026-12-22: "Roda
# num emulador"): installs the debug APK, puts the real pack
# (.github/x11/media/real) in one folder, pictures and videos taking turns,
# opens its first picture through the debug bridge, then swipes through it
# with real touches (input swipe) while the screen is recorded. Writes into
# <out>: screenshots, the recording, the bridge's state and log, logcat.
#
#   .github/emulator/run.sh <apk> <out>
set -euo pipefail

apk=$1
out=$2
pkg=com.rocha.owlview.debug
activity=com.rocha.owlview.PlayerActivity
port=8746  # The .debug app's debug bridge (src/core/addresses.h).
token=emulator-run-$RANDOM$RANDOM$RANDOM
dir=/sdcard/Pictures/OwlEmu
here=$(dirname "$0")
real="$here/../x11/media/real"
mkdir -p "$out"

shot() { adb exec-out screencap -p > "$out/$1.png"; }
api() { curl -s --max-time 10 -H "Authorization: Bearer $token" "$@"; }
command() {
  api -X POST -H 'Content-Type: application/json' -d "$1" \
    "http://127.0.0.1:$port/debug/command" | tee -a "$out/commands.txt"
  echo >> "$out/commands.txt"
}

adb wait-for-device
adb shell getprop ro.product.cpu.abilist | tee "$out/abilist.txt"
adb shell getprop ro.build.version.release | tee "$out/android.txt"
# sys.boot_completed comes a little before the package service takes an
# install (a run failed with "Failure calling service package: Broken
# pipe"): the service answering first, then up to three tries.
for _ in $(seq 1 30); do
  adb shell pm path android > /dev/null 2>&1 && break
  sleep 2
done
installed=0
for try in 1 2 3; do
  if adb install -r -g "$apk" 2>&1 | tee -a "$out/install.txt" | grep -q '^Success'; then
    installed=1
    break
  fi
  echo "install try $try failed" | tee -a "$out/install.txt"
  sleep 10
done
[ "$installed" = 1 ] || { echo "::error::the APK didn't install"; exit 1; }
adb shell appops set "$pkg" MANAGE_EXTERNAL_STORAGE allow
# Android's own dialogs covered the screen in the first full run and took
# every swipe: the full screen tip ("Viewing full screen") and the app's
# battery request ("Let app always run in background?"). The tip marked
# seen, the app on the battery whitelist: neither shows.
adb shell settings put secure immersive_mode_confirmations confirmed
adb shell dumpsys deviceidle whitelist +"$pkg"
adb shell cmd appops set "$pkg" RUN_ANY_IN_BACKGROUND allow

# Pictures and videos taking turns, by name: the folder's order.
adb shell mkdir -p "$dir"
pictures=("$real"/*.jpg)
videos=("$real"/*.mp4)
n=0
for i in "${!pictures[@]}"; do
  adb push -q "${pictures[$i]}" "$dir/$(printf %02d $n)-$(basename "${pictures[$i]}")"
  n=$((n + 1))
  if [ "$i" -lt "${#videos[@]}" ]; then
    adb push -q "${videos[$i]}" "$dir/$(printf %02d $n)-$(basename "${videos[$i]}")"
    n=$((n + 1))
  fi
done
adb shell ls "$dir" | tee "$out/folder.txt"
first=$(adb shell ls "$dir" | head -n 1 | tr -d '\r')

# The bridge's token, where the debuggable app reads it (run-as).
adb shell "run-as $pkg sh -c 'mkdir -p files && echo $token > files/debug-bridge.token'"
adb logcat -c
adb logcat -v time > "$out/logcat.txt" 2>&1 &
logcat=$!
adb shell am start -S -n "$pkg/$activity" --es devArgs --debug-bridge
adb forward "tcp:$port" "tcp:$port"
for _ in $(seq 1 90); do
  if api "http://127.0.0.1:$port/debug/state" > "$out/state-start.json" &&
     [ -s "$out/state-start.json" ]; then
    break
  fi
  sleep 2
done
sleep 5
shot 01-start

# The app's log is off by default: on, at debug, before the play, so the
# run's app-log.json says what the player did (a run ended on the Home with
# nothing playing and a log of one line).
command '{"name":"log","args":{"state":"on"}}'
command '{"name":"level","args":{"level":"debug"}}'
command "{\"name\":\"play\",\"args\":{\"url\":\"file://$dir/$first\"}}"
sleep 6
shot 02-first

# The swipes, recorded: to the next one (finger to the left) through the
# folder, then back.
read -r width height < <(adb shell wm size | sed -n 's/.*: \([0-9]*\)x\([0-9]*\).*/\1 \2/p' | tail -n 1)
# The swipes' times count from the recording's start (swipes.txt).
start=$(date +%s.%N)
adb shell screenrecord --time-limit 60 --bit-rate 8000000 /sdcard/swipes.mp4 &
recording=$!
sleep 2
swipe() {
  echo "$(echo "$(date +%s.%N) - $start" | bc) $1" >> "$out/swipes.txt"
  adb shell input swipe "$2" $((height / 2)) "$3" $((height / 2)) 120
  sleep 4
}
for _ in $(seq 1 $((n - 1))); do
  swipe next $((width * 8 / 10)) $((width * 2 / 10))
done
for _ in 1 2 3; do
  swipe previous $((width * 2 / 10)) $((width * 8 / 10))
done
adb shell pkill -INT screenrecord || true
wait "$recording" || true
sleep 2
adb pull /sdcard/swipes.mp4 "$out/swipes.mp4"
shot 03-end

api "http://127.0.0.1:$port/debug/state" > "$out/state-end.json" || true
api "http://127.0.0.1:$port/debug/log" > "$out/app-log.json" || true
kill "$logcat" || true
