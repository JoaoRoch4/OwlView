# shellcheck shell=bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The debug app in the emulator, for the scripts here (run.sh,
# kotlin-perf.sh), which source it with $out set: installs it with its
# permissions, gives it the real pack, and talks to its debug bridge.

activity=com.rocha.owlview.PlayerActivity
token=emulator-run-$RANDOM$RANDOM$RANDOM
dir=/sdcard/Pictures/OwlEmu
real="$(dirname "${BASH_SOURCE[0]}")/../x11/media/real"

# The APK's package, .debug or .reldebug, and where its debug bridge listens
# (src/core/serveraddresses.h).
use_app() {
  local tools=("$ANDROID_HOME"/build-tools/*/)
  pkg=$("${tools[-1]}aapt2" dump packagename "$1")
  case $pkg in
    *.debug) port=8746 ;;
    *.reldebug) port=8747 ;;
    *) echo "::error::$pkg isn't a debuggable app"; return 1 ;;
  esac
}

shot() { adb exec-out screencap -p > "$out/$1.png"; }
api() { curl -s --max-time 10 -H "Authorization: Bearer $token" "$@"; }
command() {
  api -X POST -H 'Content-Type: application/json' -d "$1" \
    "http://127.0.0.1:$port/debug/command" | tee -a "$out/commands.txt"
  echo >> "$out/commands.txt"
}

# Android has just started, and its first minutes are the busiest: until its
# load settles, or 3 min.
settle() {
  local load
  for _ in $(seq 1 36); do
    load=$(adb shell cat /proc/loadavg | cut -d. -f1)
    if [ "${load:-99}" -lt 4 ]; then break; fi
    sleep 5
  done
  echo "the emulator's load: $(adb shell cat /proc/loadavg)"
}

install_app() {
  adb install -r -g "$1" 2>&1 | tee "$out/install.txt"
  adb shell appops set "$pkg" MANAGE_EXTERNAL_STORAGE allow
  # Android's own dialogs covered the screen in the first full run and took
  # every swipe: the full screen tip ("Viewing full screen") and the app's
  # battery request ("Let app always run in background?"). The tip marked
  # seen, the app on the battery whitelist: neither shows.
  adb shell settings put secure immersive_mode_confirmations confirmed
  adb shell dumpsys deviceidle whitelist +"$pkg"
  adb shell cmd appops set "$pkg" RUN_ANY_IN_BACKGROUND allow
  settle
}

# Pictures and videos taking turns, by name: the folder's order.
# n is how many.
push_pack() {
  local pictures videos i
  # Booted isn't ready: for some seconds the storage refuses a new file
  # ("Operation not permitted", 2026-12-23).
  for _ in $(seq 1 60); do
    if adb shell "mkdir -p $dir && touch $dir/.ready && rm $dir/.ready" 2> /dev/null; then break; fi
    sleep 2
  done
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
}

# The bridge's token, where the debuggable app reads it (run-as).
write_token() {
  adb shell "run-as $pkg sh -c 'mkdir -p files && echo $token > files/debug-bridge.token'"
}

wait_for_bridge() {
  adb forward "tcp:$port" "tcp:$port"
  for _ in $(seq 1 90); do
    if api "http://127.0.0.1:$port/debug/state" > "$out/state-start.json" &&
       [ -s "$out/state-start.json" ]; then
      break
    fi
    sleep 2
  done
}
