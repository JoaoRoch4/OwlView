#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# `blur off` behind the phone's lock, in an Android emulator (emulator.yml with
# lock=true; the user, 2026-12-26: "E tem como para ligar esse modo chamar o
# PIN ou a digital do Android?"). With no lock on the phone it just goes off;
# with a PIN, Android asks, and the blur stays until the PIN is typed: a Back
# or a wrong PIN shows nothing. Writes into <out>: a picture of each step, the
# commands' answers and logcat.
#
#   .github/emulator/lock.sh <apk> <out>
set -euo pipefail

apk=$1
out=$2
pin=4826
mkdir -p "$out"
# shellcheck source=app.sh
. "$(dirname "$0")/app.sh"
fail() { echo "::error::$1"; exit 1; }
trap 'shot 99-end; adb shell locksettings clear --old '"$pin"' > /dev/null 2>&1 || true' EXIT

adb wait-for-device
use_app "$apk"
install_app "$apk"
push_pack
adb logcat -c
adb logcat -v time > "$out/logcat.txt" 2>&1 &
adb shell am start -S -n "$pkg/$activity" --es devArgs --debug-bridge > /dev/null
wait_for_bridge
sleep 8

# blur [on|off]: what the command answers.
blur() { command "{\"name\":\"blur\",\"args\":{\"state\":\"${1:-}\"}}" | jq -r .text; }
# is <on|off>: within ten seconds.
is() {
  for _ in $(seq 1 20); do
    if [ "$(blur)" = "blur $1" ]; then return 0; fi
    sleep 0.5
  done
  fail "the blur isn't $1: $(blur)"
}
# Android's window over the app, or gone.
asks() {
  for _ in $(seq 1 20); do
    if adb shell dumpsys window windows | grep -qE 'Window #.*(BiometricPrompt|ConfirmDeviceCredential)'; then return 0; fi
    sleep 0.5
  done
  adb shell dumpsys window windows > "$out/windows.txt"
  fail "Android asked nothing"
}

shot 01-as-it-is
blur on
is on
sleep 2
shot 02-blurred

echo "no lock on the phone: off at once"
blur off
is off

echo "a PIN on the phone"
adb shell locksettings set-pin "$pin"
blur on
is on
blur off | tee "$out/asking.txt"
grep -q 'until the phone' "$out/asking.txt" || fail "blur off didn't say it asks"
asks
shot 03-asking
is on

echo "given up: it stays"
adb shell input keyevent KEYCODE_BACK
sleep 3
is on
shot 04-given-up

echo "a wrong PIN: it stays"
blur off
asks
sleep 2
adb shell input text 1111
adb shell input keyevent KEYCODE_ENTER
sleep 3
is on
shot 05-wrong

echo "the right one: off"
adb shell input text "$pin"
adb shell input keyevent KEYCODE_ENTER
is off
sleep 2
shot 06-shown
echo "the blur is behind the phone's lock"
