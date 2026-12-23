#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# A perf of the Kotlin (emulator.yml with perf=true; the user, 2026-12-23:
# "Faz um perf no Kotlin que a gente só fez em C++"). Each APK in turn goes
# through the same scenes while ART traces its methods, twice each: sampled
# every millisecond, for the times, and every call, for how many there are
# (tracing each call makes them slower). Writes into <out>/<n>: the traces,
# report.txt (arttrace.py), stacks.txt (lldb_stacks.py) and logcat. Android
# traces only a debuggable app: the release goes through the scenes untraced,
# to show that it opens and stays open.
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
  if [ -z "$debuggable" ]; then "$2"; return 0; fi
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
  if [ -z "$debuggable" ]; then
    adb shell "${launch[@]}" -S --es devArgs --debug-bridge
    wait_for_bridge || true
    sleep 3
    return 0
  fi
  for how in sampled every-call; do
    flags=(--sampling 1000)
    if [ "$how" = every-call ]; then flags=(); fi
    adb shell "${launch[@]}" -S --start-profiler "$remote/start-$how.trace" \
      "${flags[@]}" --streaming --es devArgs --debug-bridge
    wait_for_bridge || true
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

# The threads' native stacks by lldb while the app goes out and back
# (lldb_stacks.py; the user, 2026-12-23: "Usa o lldb"). The last scene: adbd
# as root, for lldb-server to attach, and an app stopped at each sample. What
# goes wrong here is said and loses nothing of the rest.
stacks() {
  local tools=${ANDROID_NDK_LATEST_HOME:-$ANDROID_NDK_HOME}/toolchains/llvm/prebuilt/linux-x86_64
  local servers=("$tools"/lib/clang/*/lib/linux/x86_64/lldb-server) pid lldb
  adb root > /dev/null && timeout 60 adb wait-for-device
  adb push -q "${servers[-1]}" /data/local/tmp/lldb-server
  adb shell chmod 755 /data/local/tmp/lldb-server
  pid=$(adb shell pidof "$pkg" | tr -d '\r')
  adb shell /data/local/tmp/lldb-server platform --server \
    --listen unix-abstract:///owl-lldb > "$out/lldb-server.txt" 2>&1 &
  sleep 2
  OWL_PID=$pid OWL_OUT=$out/stacks.txt OWL_SAMPLES=120 \
    OWL_REMOTE="unix-abstract-connect://[$(adb get-serialno | tr -d '\r')]/owl-lldb" timeout 240 \
    "$tools/bin/lldb.sh" -b -o "command script import $here/lldb_stacks.py" \
    > "$out/lldb.txt" 2>&1 &
  lldb=$!
  while kill -0 "$lldb" 2> /dev/null; do back; done
  wait "$lldb" || true
  adb shell pkill lldb-server || true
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

# The app answers, and it never fell: Android names it in either report, the
# Java's and the native one.
alive() {
  api -f "http://127.0.0.1:$port/debug/state" > "$out/state-end.json" &&
    ! grep -E "Process: $pkg|>>> $pkg <<<" "$out/logcat.txt"
}

# yt-dlp once, by a page that isn't a video: its library is called from the
# C++ alone, where only a call shows a method R8 dropped. What it answered is
# in the app's log and state.
ytdlp() {
  command '{"name":"log","args":{"state":"on"}}' || true
  command '{"name":"play","args":{"url":"https://example.com/"}}' || true
  for _ in $(seq 1 45); do
    api "http://127.0.0.1:$port/debug/log" > "$out/app-log.txt" || true
    if grep -q "yt-dlp: prepared" "$out/app-log.txt"; then break; fi
    sleep 2
  done
  sleep 15
  api "http://127.0.0.1:$port/debug/log" > "$out/app-log.txt" || true
  api "http://127.0.0.1:$port/debug/state" > "$out/app-state.txt" || true
  shot yt-dlp
}

# yt-dlp's ffmpeg, as yt-dlp runs it: the video of one file and the audio of
# another into an MP4, with the Python's folder in LD_LIBRARY_PATH, whose
# libc++ isn't the app's. An APK from before 0.1.124 has another one there.
joined() {
  local lib run python=/data/local/tmp/owl-python
  local in=$python/in.mp4
  lib=$(adb shell dumpsys package "$pkg" | tr -d '\r' |
    sed -n 's/^ *legacyNativeLibraryDir=//p' | head -n 1)
  lib=$(adb shell "ls -d $lib/*" | tr -d '\r' | head -n 1)
  if ! adb shell "ls $lib" | grep -q libffmpeg_tool.so; then return 0; fi
  adb shell "mkdir -p $python && rm -f $python/*.mp4"
  adb push -q "$here/../../tests/data/media/h264_sdr.mp4" "$in"
  adb shell "echo no library > $python/libc++_shared.so"
  # FFmpeg's programs, not the launchers yt-dlp starts them by: a launcher's
  # execv fails under the emulator's ARM translator ("Argument list too long",
  # of some 300 bytes) and works on Android's own ARM libraries (2026-12-23,
  # docs/emulator.md). The translator hands an ARM program the library path
  # under a name of its own.
  run="BERBERIS_GUEST_LD_LIBRARY_PATH=$lib:$python $lib"
  adb shell "$run/libffprobe_tool.so -hide_banner $in" \
    > "$out/ffmpeg.txt" 2>&1 || true
  adb shell "$run/libffmpeg_tool.so -hide_banner -y \
    -i $in -i $in -map 0:v:0 -map 1:a:0 -c copy -movflags +faststart \
    $python/joined.mp4 < /dev/null; echo code \$?" >> "$out/ffmpeg.txt" 2>&1 || true
  adb shell "$run/libffprobe_tool.so -hide_banner \
    $python/joined.mp4" >> "$out/ffmpeg.txt" 2>&1 || true
  cat "$out/ffmpeg.txt"
  tr -d '\r' < "$out/ffmpeg.txt" | grep -qx 'code 0'
}

# A class or a method that isn't in the APK fails only when it is called.
gone() {
  ! grep -E 'NoSuch(Method|Field)Error|NoClassDefFoundError|ClassNotFoundException|UnsatisfiedLinkError|Resources\$NotFoundException' \
    "$out/logcat.txt" "$out/app-log.txt" "$out/app-state.txt"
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
  sign_app "$apk"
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
  ytdlp
  alive || { echo "::error::the app fell or doesn't answer ($apk)"; bad=1; }
  joined || { echo "::error::yt-dlp's ffmpeg doesn't join ($apk)"; bad=1; }
  gone || { echo "::error::a class or method is missing ($apk)"; bad=1; }
  if [ -z "$debuggable" ]; then
    kill "$logcat" || true
    continue
  fi
  stacks || true
  kill "$logcat" || true
  # A trace that can't be read is said in the report, with the others in it.
  python3 "$here/arttrace.py" "$out"/*.trace > "$out/report.txt" ||
    echo "::warning::not every trace could be read ($apk)"
  cat "$out/report.txt"
  cat "$out/stacks.txt" 2> /dev/null || tail -n 20 "$out/lldb.txt" || true
  grep -q ' ms ' "$out/report.txt" ||
    { echo "::error::no call traced ($apk)"; bad=1; }
done
exit "$bad"
