#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The app paired with the phone's own ADB, in an Android emulator (emulator.yml
# with adb=true; the user, 2026-12-25: "Faz o app se conectar no ADB, porque o
# Shizuki não tá funcionando"), as a person does it: the ADB row of the app's
# Permissions, Wireless debugging in Android's Developer options, and its code
# typed into the app's notification. There is no Shizuku in the emulator, so a
# system report of the debug bridge can only come by that ADB.
# Writes into <out>: a picture of each step, the reports, logcat.
#
#   .github/emulator/adb.sh <apk> <out>
set -euo pipefail

apk=$1
out=$2
here=$(dirname "$0")
mkdir -p "$out"
# shellcheck source=app.sh
. "$here/app.sh"
ui() { python3 "$here/ui.py" "$@"; }
trap 'shot 99-end; ui list > "$out/screen-end.txt" 2>&1 || true' EXIT

adb wait-for-device
adb shell getprop ro.build.version.release | tee "$out/android.txt"
use_app "$apk"
install_app "$apk"
adb logcat -c
adb logcat -v time > "$out/logcat.txt" 2>&1 &

# Wireless debugging wants a Wi-Fi network: the emulator's own.
adb shell svc wifi enable
for _ in $(seq 1 30); do
  if adb shell cmd wifi status | grep -q 'Wifi is connected'; then break; fi
  sleep 2
done
adb shell cmd wifi status | head -n 5 | tee "$out/wifi.txt"

open_app() {
  adb shell am start -S -n "$pkg/$activity" --es devArgs --debug-bridge > /dev/null
  wait_for_bridge
  sleep 4
}
system() { api --max-time 40 "http://127.0.0.1:$port/debug/system${1:+/$1}"; }
missing() { system | tee -a "$out/missing.txt" | jq -r .missing; echo >> "$out/missing.txt"; }
fail() { echo "::error::$1"; exit 1; }

open_app
[[ "$(missing)" == *"isn't paired"* ]] || fail "before pairing, the bridge doesn't say why there is no report"

# The app's own row.
tap() {
  api -X POST -H 'Content-Type: application/json' -d "{\"objectName\":\"$1\"}" \
    "http://127.0.0.1:$port/debug/tap" | tee -a "$out/taps.txt"
  echo " $1" >> "$out/taps.txt"
}
row() {
  api "http://127.0.0.1:$port/debug/tree" | tee "$out/tree.json" |
    jq -r --argjson high "$2" '[.items[] | select(.objectName == "'"$1"'")][0] // empty
      | select(.y > 110 and .y + .h < $high - 40) | .objectName'
}
command '{"name":"home","args":{"tab":"foryou"}}'
command '{"name":"drawer","args":{"which":"settings"}}'
sleep 2
shot 01-settings
# The tabs are a list that scrolls sideways, and Permissions is the eighth.
command '{"name":"scrollTo","args":{"objectName":"tabList","index":"7"}}'
sleep 1
tap tab-permissions
sleep 2
api "http://127.0.0.1:$port/debug/tree" | grep -q '"page-permissions"' || fail "Settings' Permissions didn't open"
read -r width height < <(adb shell wm size | sed -n 's/.*: \([0-9]*\)x\([0-9]*\).*/\1 \2/p' | tail -n 1)
# The tree counts in the app's own units.
high=$((height * 160 / $(adb shell wm density | sed -n 's/.*: \([0-9]*\).*/\1/p' | tail -n 1)))
for _ in $(seq 1 12); do
  if [ -n "$(row access-adb "$high")" ]; then break; fi
  adb shell input swipe $((width * 6 / 10)) $((height * 7 / 10)) $((width * 6 / 10)) $((height * 5 / 10)) 400
  sleep 1
done
shot 02-permissions
# Hidden Developer options, as a new phone has them: the app leads to where
# they are brought out.
adb shell settings put global development_settings_enabled 0
tap access-adb | grep -q '"ok":true' || fail "the Permissions page has no ADB row in reach"
# Not by ui.py: that screen counts the phone's up time by the second, and
# uiautomator waits for a second in which nothing changes.
sleep 3
adb shell dumpsys activity activities | grep -q 'topResumedActivity=.*MyDeviceInfo' ||
  fail "hidden Developer options lead nowhere"
shot 02-about-phone
adb shell settings put global development_settings_enabled 1
adb shell am start -n "$pkg/$activity" > /dev/null
sleep 3
tap access-adb
sleep 3
shot 03-developer-options

# Android's side.
ui tap '^(Use )?Wireless debugging$'
sleep 2
shot 04-wireless
if ! ui read 'Pair device with pairing code' 3; then
  ui tap '^Use wireless debugging$'
  # "Allow wireless debugging on this network?"
  ui tap '^Always allow on this network$' 10 || true
  ui tap '^Allow$' 10 || true
fi
ui tap 'Pair device with pairing code' 30
sleep 2
shot 05-code
code=$(ui read '^\d{6}$')
echo "Android's code has ${#code} digits"

# Another code first: the app says so, and asks again.
answer() {
  adb shell cmd statusbar expand-notifications
  ui tap '^(Type the code|TYPE THE CODE)$'
  sleep 1
  adb shell input text "$1"
  shot "$2"
  ui tap '^Send$'
}
answer 12 06-short
ui read 'The code has 6 digits'
adb shell cmd statusbar collapse
answer "$code" 07-typed
ui read 'Paired\. OwlView can now use' 40
shot 08-paired
adb shell cmd statusbar collapse
sleep 1
shot 09-device-listed
ui list > "$out/wireless-debugging.txt"

# What it is for: Android's shell says of the app what the app can't ask.
reports() {
  local name want bytes
  [ -z "$(missing)" ] || fail "$1: a report is still missing something"
  while read -r name want; do
    system "$name" > "$out/$1-$name.txt"
    bytes=$(wc -c < "$out/$1-$name.txt")
    echo "$1 $name: $bytes bytes"
    grep -q "$want" "$out/$1-$name.txt" || fail "$1: the $name report isn't one: $(head -c 300 "$out/$1-$name.txt")"
  done
}
adb shell am start -n "$pkg/$activity" > /dev/null
sleep 2
shot 10-row-on
# Of the exits, the title: here the app never ended by itself.
reports paired << EOF
memory MEMINFO.*$pkg
exits PROCESS EXIT INFO
frames $pkg
process $pkg
threads THREAD
heat Thermal
logcat $pkg
EOF
system crashes > "$out/paired-crashes.txt"
if grep -q 'no report' "$out/paired-crashes.txt"; then fail "no crashes report"; fi
system nothing | tee "$out/unknown.txt" | grep -q 'a report is one of' || fail "a name that isn't on the list got through"

# Started again, the app still has its key.
open_app
reports restarted <<< "heat Thermal"

# Off and on again: another port, which the app finds by itself.
adb shell settings put global adb_wifi_enabled 0
sleep 3
[[ "$(missing)" == *"Wireless debugging is off"* ]] || fail "the bridge doesn't say that Wireless debugging is off"
adb shell settings put global adb_wifi_enabled 1
sleep 5
reports switched <<< "heat Thermal"
echo "paired with the phone's ADB: every report came"
