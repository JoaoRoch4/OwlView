#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
# Asks the app's debug bridge (/debug/*). Its address, port and token are drawn
# each time it is switched on (Settings, Image Board Helper, "Debug server for
# agents"; or --debug-bridge), and only Android's shell can read them: this
# asks it by Shizuku's rish, or by adb.
#
#   tools/debug-bridge.sh [-p <package>] where            its address and token
#   tools/debug-bridge.sh [-p <package>] state|tree|...   GET /debug/<route>
#   tools/debug-bridge.sh stream                          the log as it comes
#   tools/debug-bridge.sh command '{"name":"help"}'       POST /debug/<route>
#
# The package is com.rocha.owlview, or .debug or .reldebug after it.
set -eu

package=com.rocha.owlview
if [ "${1:-}" = -p ]; then
  package=$2
  shift 2
fi
if [ $# -eq 0 ]; then
  sed -n '3,14s/^# \{0,1\}//p' "$0"
  exit 2
fi

service="dumpsys activity service $package/com.rocha.owlview.BridgeService"
if command -v rish > /dev/null 2>&1; then
  dump=$(rish -c "$service" 2> /dev/null)
else
  # shellcheck disable=SC2086  # ADB may carry -s <serial>.
  dump=$(${ADB:-adb} shell "$service")
fi
line=$(printf '%s\n' "$dump" | tr -d '\r' |
  sed -n 's/.*agent \([0-9.]*:[0-9]*\) token=\([^ ]*\).*/\1 \2/p' | head -n 1)
if [ -z "$line" ]; then
  echo "$package's debug bridge is off (or the app is closed)" >&2
  exit 1
fi
address=${line% *}
token=${line#* }
if [ "$1" = where ]; then
  echo "$address $token"
  exit 0
fi
# From a computer: adb reaches the phone's 127.0.0.1 alone, where
# --debug-bridge listens.
if ! command -v rish > /dev/null 2>&1; then
  # shellcheck disable=SC2086
  address=127.0.0.1:$(${ADB:-adb} forward tcp:0 "tcp:${address#*:}")
fi

if [ $# -gt 1 ]; then
  set -- "$1" -X POST -H 'Content-Type: application/json' -d "$2"
fi
route=$1
shift
exec curl -sSN -H "Authorization: Bearer $token" "$@" \
  "http://$address/debug/$route"
