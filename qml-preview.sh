#!/bin/sh
# Live QML preview: runs the preview build (build/build-termux-preview/, preset
# termux-preview: ./buildApk.py --preview) under Qt's qmlpreview on
# Termux:X11. qmlpreview starts the app with QML debugging, watches the .qml
# files and swaps each one saved into the running app: layout, colors, texts
# and animations change at once, with the real C++ types. C++ changes still
# need a build. The .qrc files the build generated tell qmlpreview which
# source file each qrc: path is. Arguments go to the app. Log in Termux's
# $PREFIX/tmp/qmlpreview.log. Like run-termux.sh, it hands itself to native
# Termux when started in the Fedora container.
cd "$(dirname "$0")" || exit 1
if [ -f /etc/fedora-release ]; then
  exec native sh qml-preview.sh "$@"
fi

P=/data/data/com.termux/files/usr
export PATH=$P/bin:/system/bin TMPDIR=$P/tmp
unset LD_LIBRARY_PATH
APP=build/build-termux-preview/MediaPlayerApp
if [ ! -x "$APP" ]; then
  echo "qml-preview: no $APP; build it with ./buildApk.py --preview" >&2
  exit 1
fi
# Termux:X11, unless PREVIEW_DISPLAY names another X server (a test Xvfb).
if [ -z "$PREVIEW_DISPLAY" ]; then
  sh x11.sh || exit 1
fi
export DISPLAY=${PREVIEW_DISPLAY:-:0} QT_QPA_PLATFORM=xcb
export PULSE_SERVER=tcp:127.0.0.1:4713
export XDG_RUNTIME_DIR=$TMPDIR/runtime-$(id -u)
# Mesa's software renderer, as run-termux.sh (VirGL aborted the app).
unset GALLIUM_DRIVER MESA_GL_VERSION_OVERRIDE
[ -f "$XDG_RUNTIME_DIR/apps-dbus.sh" ] && . "$XDG_RUNTIME_DIR/apps-dbus.sh"

# One --resource per module's .qrc (the project's paths have no spaces).
RESOURCES=
for qrc in build/build-termux-preview/.qt/rcc/*.qrc build/build-termux-preview/*/.qt/rcc/*.qrc; do
  [ -f "$qrc" ] && RESOURCES="$RESOURCES --resource $qrc"
done
# qmlpreview 6.12 reads commands from stdin and quits at its end: with
# </dev/null it stopped the app at once. A FIFO opened read-write never ends.
FIFO=$TMPDIR/qmlpreview.in
if [ ! -p "$FIFO" ]; then
  rm -f "$FIFO" && mkfifo "$FIFO" || exit 1
fi
# shellcheck disable=SC2086
setsid -f "$P/lib/qt6/bin/qmlpreview" $RESOURCES "$APP" "$@" \
  >"$TMPDIR/qmlpreview.log" 2>&1 <>"$FIFO"
echo "QML preview on ${DISPLAY}: save a .qml file and it reloads (log: $TMPDIR/qmlpreview.log)"
