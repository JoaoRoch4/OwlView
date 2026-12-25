#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The app in an Android emulator (emulator.yml; the user, 2026-12-22: "Roda
# num emulador"): installs the debug APK, puts the real pack
# (.github/x11/media/real) in one folder, pictures and videos taking turns,
# opens its first picture through the debug bridge, then swipes through it
# with real touches (input swipe) while the screen is recorded. Before that,
# it starts the app 4 times (check_starts). Writes into <out>: screenshots,
# the recording, the bridge's state and log, logcat, starts.txt.
#
#   .github/emulator/run.sh <apk> <out>
set -euo pipefail

apk=$1
out=$2
mkdir -p "$out"
# shellcheck source=app.sh
. "$(dirname "$0")/app.sh"

adb wait-for-device
adb shell getprop ro.product.cpu.abilist | tee "$out/abilist.txt"
adb shell getprop ro.build.version.release | tee "$out/android.txt"
use_app "$apk"
install_app "$apk"
check_starts 4
push_pack
first=$(adb shell ls "$dir" | head -n 1 | tr -d '\r')

adb logcat -c
adb logcat -v time > "$out/logcat.txt" 2>&1 &
logcat=$!
adb shell am start -S -n "$pkg/$activity" --es devArgs --debug-bridge
wait_for_bridge
sleep 5
shot 01-start
# The APK's own lldb-server (tools/lldb.sh) is installed, with leave to run,
# and the app's name reaches it. It isn't run: the emulator's translator of ARM
# code falls on it (a pointer with its top byte set, which ARM ignores and x86
# doesn't; run 51760023536), and lldb can't hold a translated app anyway.
if unzip -l "$apk" | grep 'liblldb-server\.so' > /dev/null; then
  server=$(adb shell pm path "$pkg" | tr -d '\r' |
    sed -n 's,^package:\(.*\)/base\.apk$,\1,p')/lib/arm64/liblldb-server.so
  adb shell "run-as $pkg sh -c 'test -x $server && ls -l $server'" | tee "$out/lldb-server.txt"
  grep -q 'liblldb-server\.so' "$out/lldb-server.txt" ||
    { echo "::error::the app can't run its lldb-server: $server"; exit 1; }
fi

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

# The small window over the other apps (2026-12-24): a video plays, the user
# goes home, and it goes on there; back in the app, it is whole again.
# The player is shown as a tap on its notification shows it: the bridge's play
# leaves the home screen over it, and then leaving takes nothing along.
adb push -q "$(dirname "$0")/../../tests/data/media/long.mp4" "$dir/99-long.mp4"
pinned() { adb shell dumpsys activity activities | grep "$pkg" | grep -q "mode=pinned"; }
# wait_for <seconds> <command…>: until it holds.
wait_for() {
  local tries=$1
  shift
  for _ in $(seq 1 "$tries"); do
    if "$@"; then return 0; fi
    sleep 1
  done
  return 1
}
command "{\"name\":\"play\",\"args\":{\"url\":\"file://$dir/99-long.mp4\"}}"
adb shell am start -a android.intent.action.MAIN -n "$pkg/$activity" \
  --es com.rocha.owlview.extra.PLACE player > /dev/null
sleep 2
api "http://127.0.0.1:$port/debug/state" > "$out/state-player.json" || true
adb shell input keyevent KEYCODE_HOME
if ! wait_for 6 pinned; then
  echo "::error::a playing video didn't go to the small window"
  pip_failed=1
fi
sleep 3  # It is still shrinking.
shot 04-small-window
adb shell dumpsys activity activities > "$out/activities-pip.txt"
adb shell am start -n "$pkg/$activity" > /dev/null
sleep 4
shot 05-back
if pinned; then
  echo "::error::the small window didn't grow back into the app"
  pip_failed=1
fi

# "Create the thumbnail cache" (2026-12-24): with the pages gone, every one
# comes back, and off the screen a foreground service keeps it going.
pages() { adb shell run-as "$pkg" find . -name '*.ktx2' | grep -c ktx2 || true; }
adb shell run-as "$pkg" find . -name '*.ktx2' -delete
before=$(pages)
command '{"name":"log","args":{"state":"on"}}'  # Its line says it ended.
command '{"name":"thumbCache"}'
sleep 1
shot 06-thumb-cache
adb shell input keyevent KEYCODE_HOME
sleep 1
adb shell dumpsys activity services "$pkg" > "$out/services-cache.txt"
all_pages() { [ "$(pages)" -ge "$n" ]; }
# The debug build's encoder isn't optimized: 13 files took 69 s here.
if ! wait_for 240 all_pages; then
  echo "::error::the thumbnail cache isn't whole: $(pages) of $n (from $before)"
  cache_failed=1
fi
echo "thumbnail cache: $(pages) pages of $n files, from $before" | tee "$out/cache.txt"
# Its last line, "thumb cache: 14 of 14 files in … ms": the window over the
# app closes only then (a page may come from the gallery's own threads first).
cache_line() {
  api "http://127.0.0.1:$port/debug/log" | grep -o 'thumb cache: [0-9]* of [^"]*' \
    > "$out/cache-line.txt"
}
if ! wait_for 120 cache_line; then
  echo "::error::the thumbnail cache never said it ended"
  cache_failed=1
fi
tee -a "$out/cache.txt" < "$out/cache-line.txt"
adb shell am start -n "$pkg/$activity" > /dev/null
sleep 2
shot 07-cache-ready

# Many files at once (2026-12-24): one ticked by its square, then all, then
# the trash; they leave the folder.
tap() {
  api -X POST -H 'Content-Type: application/json' -d "{\"objectName\":\"$1\"}" \
    "http://127.0.0.1:$port/debug/tap" | tee -a "$out/taps.txt"
  echo " $1" >> "$out/taps.txt"
  sleep 2
}
files() { adb shell ls "$dir" | tr -d '\r' | grep -c . || true; }
tap thumbCacheButton  # Close.
# The rail lies over the left column's corners until it hides, and a tap there
# is the rail's: home again, and a longer wait, until one is ticked.
ticked() {
  command '{"name":"home","args":{"tab":"foryou"}}'
  sleep 8
  tap pickBox
  api "http://127.0.0.1:$port/debug/tree" | grep -q '"selectionAll"'
}
if ! wait_for 4 ticked; then
  echo "::error::no thumbnail was ticked"
  many_failed=1
fi
shot 08-ticked
tap selectionAll
tap selection-trash
shot 09-asked
# What Android's media index knows of them, before (the app has it read the
# others in: MediaScan.kt).
adb shell content query --uri content://media/external/file --projection _data \
  --where "\"_data like '%OwlEmu/%'\"" > "$out/index.txt" 2>&1 || true
tap selectionConfirmYes
no_files() { [ "$(files)" -eq 0 ]; }
if ! wait_for 90 no_files; then
  echo "::error::$(files) files stayed after the trash"
  many_failed=1
fi
echo "files left: $(files)" | tee "$out/many.txt"
api "http://127.0.0.1:$port/debug/log" | grep -o 'trash: [^"]*' >> "$out/many.txt" || true
shot 10-trashed

api "http://127.0.0.1:$port/debug/state" > "$out/state-end.json" || true
api "http://127.0.0.1:$port/debug/log" > "$out/app-log.json" || true
kill "$logcat" || true
[ -z "${pip_failed:-}${cache_failed:-}${many_failed:-}" ]
