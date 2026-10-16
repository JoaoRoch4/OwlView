#!/bin/sh
# Opens the Termux build (build-termux/MediaPlayerApp, ./buildApk.py --termux)
# on Termux:X11, alone, without a desktop: ~/abrir-app.sh brings up the X
# server, VirGL, a D-Bus session and Openbox (which maximizes the window) when
# they aren't running, and Termux:X11 to the front. Arguments go to the app (a
# file or URL to play). Log in Termux's $PREFIX/tmp/qtmediaplayer.log.
# From the Fedora container it hands itself to native Termux through `native`.
cd "$(dirname "$0")" || exit 1
if [ -f /etc/fedora-release ]; then
  exec native sh run-termux.sh "$@"
fi

P=/data/data/com.termux/files/usr
# native's jobs inherit the container's PATH; termux-x11 and am call getprop.
export PATH=$P/bin:/system/bin TMPDIR=$P/tmp
unset LD_LIBRARY_PATH
if [ ! -x build-termux/MediaPlayerApp ]; then
  echo "run-termux: no build-termux/MediaPlayerApp; build it with ./buildApk.py --termux" >&2
  exit 1
fi
bash ../abrir-app.sh x11 || exit 1

export DISPLAY=:0 QT_QPA_PLATFORM=xcb PULSE_SERVER=tcp:127.0.0.1:4713
export XDG_RUNTIME_DIR=$TMPDIR/runtime-$(id -u)
# Mesa's software renderer, not VirGL: with GALLIUM_DRIVER=virpipe (what
# abrir-app.sh gives VS Code and Kate) the app aborted at start with "stack
# corruption detected (-fstack-protector)" (2026-10-16).
unset GALLIUM_DRIVER MESA_GL_VERSION_OVERRIDE
# The D-Bus session abrir-app.sh started for the native apps.
[ -f "$XDG_RUNTIME_DIR/apps-dbus.sh" ] && . "$XDG_RUNTIME_DIR/apps-dbus.sh"
setsid -f ./build-termux/MediaPlayerApp "$@" >"$TMPDIR/qtmediaplayer.log" 2>&1 </dev/null
echo "Media Player opening on Termux:X11 (log: $TMPDIR/qtmediaplayer.log)"
