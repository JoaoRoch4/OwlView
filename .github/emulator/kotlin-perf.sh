#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# A perf of the Kotlin (emulator.yml with perf=true; the user, 2026-12-23:
# "Faz um perf no Kotlin que a gente só fez em C++"). Each APK in turn goes
# through the same scenes while ART traces its methods, twice each: sampled
# every millisecond, for the times, and every call, for how many there are
# (tracing each call makes them slower). Writes into <out>/<n>: the traces,
# report.txt (arttrace.py) and logcat.
#
#   .github/emulator/kotlin-perf.sh <out> <apk>...
#
# The times are the emulator's: which thread waits, and for what, holds for a
# phone; how long doesn't.
set -euo pipefail

all=$1
shift
here=$(dirname "$0")
out=$all
mkdir -p "$out"
# shellcheck source=app.sh
. "$here/app.sh"
remote=/data/local/tmp/owl-perf

# Android writes the trace after it answers: wait for the size to settle.
fetch() {
  local size=-1 now
  for _ in $(seq 1 60); do
    now=$(adb shell stat -c %s "$remote/$1.trace" 2> /dev/null | tr -d '\r')
    if [ -n "$now" ] && [ "$now" -gt 0 ] && [ "$now" = "$size" ]; then break; fi
    size=${now:-0}
    sleep 1
  done
  adb pull -q "$remote/$1.trace" "$out/$1.trace" || echo "no trace of $1"
}

stop_trace() {
  adb shell am profile stop "$pkg"
  fetch "$1"
}

# traced <name> <scene>: the scene, sampled and then with every call.
traced() {
  local how
  for how in sampled every-call; do
    local flags=(--sampling 1000)
    if [ "$how" = every-call ]; then flags=(--streaming); fi
    adb shell am profile start "${flags[@]}" "$pkg" "$remote/$1-$how.trace"
    "$2"
    stop_trace "$1-$how"
  done
}

# The app opens; not in traced(), as ART has to begin with it.
opening() {
  local how flags
  for how in sampled every-call; do
    flags=(--sampling 1000)
    if [ "$how" = every-call ]; then flags=(); fi
    adb shell "${launch[@]}" -S --start-profiler "$remote/start-$how.trace" \
      "${flags[@]}" --streaming --es devArgs --debug-bridge
    wait_for_bridge
    sleep 3
    stop_trace "start-$how"
  done
}

# Out of the app and back, five times: its return to the front.
back() {
  for _ in 1 2 3 4 5; do
    adb shell input keyevent KEYCODE_HOME
    sleep 2
    adb shell "${launch[@]}" > /dev/null
    sleep 2
  done
}

# A video: the media session, its notification, the headset's buttons.
playing() {
  command "{\"name\":\"play\",\"args\":{\"url\":\"file://$dir/$video\"}}" || true
  sleep 5
  for key in PAUSE PLAY NEXT NEXT PREVIOUS PAUSE; do
    adb shell input keyevent "KEYCODE_MEDIA_$key"
    sleep 2
  done
}

# The settings list the permissions; the browser, the storage's volumes.
panels() {
  for which in settings browser playlist; do
    command "{\"name\":\"drawer\",\"args\":{\"which\":\"$which\"}}" || true
    sleep 3
  done
  command '{"name":"drawer","args":{"which":""}}' || true
  sleep 1
}

adb wait-for-device
push_pack
video=$(adb shell ls "$dir" | tr -d '\r' | grep '\.mp4$' | head -n 1)
number=0
bad=0
for apk in "$@"; do
  number=$((number + 1))
  out=$all/$number
  mkdir -p "$out"
  echo "$apk" | tee "$out/apk.txt"
  use_app "$apk"
  launch=(am start -W -n "$pkg/$activity" -a android.intent.action.MAIN
          -c android.intent.category.LAUNCHER)
  # Each run signs with a debug key of its own, and both start alike: with
  # no data. The emulator's app, nobody's.
  adb uninstall "$pkg" > /dev/null 2>&1 || true
  adb shell "rm -rf $remote && mkdir -p $remote && chmod 777 $remote"
  install_app "$apk"
  adb shell dumpsys package "$pkg" | sed -n '/versionName/p' | tee -a "$out/apk.txt"
  write_token
  adb logcat -c
  adb logcat -v time > "$out/logcat.txt" 2>&1 &
  logcat=$!
  opening
  traced back back
  traced playing playing
  traced panels panels
  shot end
  kill "$logcat" || true
  # A trace that can't be read is said in the report, with the others in it.
  python3 "$here/arttrace.py" "$out"/*.trace > "$out/report.txt" ||
    echo "::warning::not every trace could be read ($apk)"
  cat "$out/report.txt"
  grep -q ' ms ' "$out/report.txt" ||
    { echo "::error::no call traced ($apk)"; bad=1; }
done
exit "$bad"
