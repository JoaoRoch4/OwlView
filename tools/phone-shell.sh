# SPDX-License-Identifier: BSD-3-Clause
# shellcheck shell=sh
# Android's shell for the scripts here, which source this: on the phone itself
# (Termux, the container) or from a computer.
#
#   phone '<command>'    runs it there, its text on stdout
#   phone_adb <words>    adb, when that is the way
#   $phone_way           adb, or rish (Shizuku's); empty: neither answers
#   $here                not empty when this runs on the phone
#
# adb goes first: it answers at once, where rish starts a Java machine per
# call, and Shizuku's service is often down or frozen (the user, 2026-12-25:
# "o Shizuki não tá funcionando"). $ADB names another adb ("adb -s <serial>").

here=
if [ -e /system/bin/app_process ] || command -v rish > /dev/null 2>&1; then here=yes; fi

phone_way=
if [ -n "${ADB:-}" ]; then
  phone_way=adb
elif [ "$(adb get-state 2> /dev/null)" = device ]; then
  ADB=adb
  phone_way=adb
elif command -v native > /dev/null 2>&1 && phone_serial=$(native --adb 2> /dev/null) && [ -n "$phone_serial" ]; then
  ADB="adb -s $phone_serial"
  phone_way=adb
elif rish -c 'echo owl' 2>&1 | tr -d '\r' | grep -qx owl; then
  phone_way=rish
fi

phone_adb() {
  # shellcheck disable=SC2086  # ADB may carry -s <serial>.
  ${ADB:-adb} "$@"
}
# rish sends what the command said to stdout on some calls and to stderr on
# others (4 of 7, 2026-12-25): both are taken.
phone() {
  if [ "$phone_way" = rish ]; then rish -c "$1" 2>&1; else phone_adb shell "$1"; fi
}
