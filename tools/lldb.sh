#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
# lldb on the running app. Its debuggable APKs carry the NDK's lldb-server
# (CMakeLists.txt), which Android's shell starts as the app (run-as), by
# Shizuku's rish or by adb: nothing is copied to the phone.
#
#   tools/lldb.sh [-p <package>]              attach, and lldb's prompt
#   tools/lldb.sh [-p <package>] -b -o 'thread backtrace all'
#                                             these commands, and out
#   tools/lldb.sh [-p <package>] check        only the server's version
#
# The package is com.rocha.owlview.debug, or .reldebug in its place. The app
# stands still while lldb has it, and goes on once lldb quits. In Termux, lldb
# is `pkg install lldb`; $LLDB names another.
set -eu

package=com.rocha.owlview.debug
if [ "${1:-}" = -p ]; then
  package=$2
  shift 2
fi
lldb=${LLDB:-lldb}

die() {
  echo "lldb.sh: $1" >&2
  exit 1
}
# Android's shell, on this phone or on adb's.
if command -v rish > /dev/null 2>&1; then
  here=yes
else
  here=
fi
phone() {
  if [ -n "$here" ]; then
    rish -c "$1"
  else
    # shellcheck disable=SC2086  # ADB may carry -s <serial>.
    ${ADB:-adb} shell "$1"
  fi
}

case $package in
  *.debug | *.reldebug) ;;
  *) die "$package isn't debuggable: use its .debug or .reldebug" ;;
esac
folder=$(phone "pm path $package" 2> /dev/null | tr -d '\r' |
  sed -n 's,^package:\(.*\)/base\.apk$,\1,p' | head -n 1) || true
[ -n "$folder" ] || die "$package isn't installed (or Android's shell doesn't answer)"
server=$folder/lib/arm64/liblldb-server.so

# In the app's own name: the only one Android lets hold it.
said=$(phone "run-as $package $server version 2>&1" | tr -d '\r') || true
case $said in
  *'lldb version'*) ;;
  *) die "$package's lldb-server doesn't run (it comes in the APK since 0.1.172): $said" ;;
esac
if [ "${1:-}" = check ]; then
  echo "$said" | head -n 1
  exit
fi
command -v "$lldb" > /dev/null 2>&1 || die "no $lldb here (in Termux: pkg install lldb)"
pid=$(phone "pidof $package" | tr -d '\r') || true
[ -n "$pid" ] || die "$package is closed: open it first"

# The phone's 127.0.0.1 is every app's: a port nobody expects, open only while
# this runs. The next one is lldb-server's own, for what it attaches to.
port=$(od -An -N2 -tu2 /dev/urandom | tr -d ' ')
port=$((port % 20000 + 30000))
log=$(mktemp)
started=
finish() {
  phone "run-as $package pkill -f liblldb-server.so" > /dev/null 2>&1 || true
  if [ -n "$started" ]; then wait "$started" 2> /dev/null || true; fi
  if [ -z "$here" ]; then
    # shellcheck disable=SC2086
    for each in $port $((port + 1)); do ${ADB:-adb} forward --remove "tcp:$each" 2> /dev/null || true; done
  fi
  rm -f "$log"
}
trap finish EXIT

# It looks for its other half as "lldb-server", which isn't its name here
# (LLDB_DEBUGSERVER_PATH), and for a folder it may write in (TMPDIR).
phone "run-as $package sh -c 'mkdir -p cache/lldb; export TMPDIR=\$PWD/cache/lldb LLDB_DEBUGSERVER_PATH=$server; exec $server platform --server --listen 127.0.0.1:$port --gdbserver-port $((port + 1))' &
  n=0
  until grep -q ':$(printf %04X "$port") 00000000:0000 0A' /proc/net/tcp; do
    n=\$((n + 1)); [ \$n -lt 100 ] || break; sleep 0.1
  done
  echo listening; wait" > "$log" 2>&1 < /dev/null &
started=$!
n=0
until grep -q '^listening' "$log"; do
  n=$((n + 1))
  [ "$n" -lt 150 ] && kill -0 "$started" 2> /dev/null || die "the server didn't start: $(cat "$log")"
  sleep 0.2
done

# On the phone itself, the app's libraries and Android's are read where they
# are; from a computer, lldb fetches them.
sysroot=
if [ -n "$here" ]; then
  sysroot=' --sysroot /'
else
  # shellcheck disable=SC2086
  for each in $port $((port + 1)); do ${ADB:-adb} forward "tcp:$each" "tcp:$each" > /dev/null; done
fi
root=$(cd "$(dirname "$0")/.." && pwd)
# Not gdbserver's shorter way: there, quitting lldb kills the app.
# ART makes signals of its own (a null in Kotlin is a SIGSEGV): they pass, and
# art_sigsegv_fault is where it stops for one that is nobody's, a real crash.
# The cloud's APK names its sources by the runner's path.
"$lldb" \
  -o "settings set target.source-map /home/runner/work/OwlView/OwlView $root" \
  -o "platform select remote-linux$sysroot" \
  -o "platform connect connect://127.0.0.1:$port" \
  -o "process attach --pid $pid" \
  -o 'process handle -n false -p true -s false SIGSEGV SIGBUS SIGUSR1 SIGQUIT SIG33' \
  -o 'breakpoint set -n art_sigsegv_fault' \
  "$@"
