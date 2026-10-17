#!/bin/sh
# Brings up what the Termux build needs on Termux:X11, each only when it isn't
# running yet: the X server, a D-Bus session and Openbox, which maximizes every
# normal window. run-termux.sh and qml-preview.sh call it natively, from this
# folder: the project's scripts live in the project (the user's rule), so it
# depends on nothing in ~/scripts. No VirGL: the app runs on Mesa's software
# renderer (see run-termux.sh). The D-Bus session goes to
# $XDG_RUNTIME_DIR/apps-dbus.sh, the file ~/scripts/abrir-app.sh also uses, so
# the native apps share one session whichever script starts it.
P=/data/data/com.termux/files/usr
export PATH=$P/bin:/system/bin TMPDIR=$P/tmp
unset LD_LIBRARY_PATH XDG_DATA_DIRS XDG_CONFIG_DIRS
export DISPLAY=:0 XDG_RUNTIME_DIR=$TMPDIR/runtime-$(id -u)
mkdir -p "$XDG_RUNTIME_DIR" && chmod 700 "$XDG_RUNTIME_DIR"

# The X server; a socket without a process is left by one that died.
if ! pgrep -f '^termux-x11 com[.]termux[.]x11' >/dev/null; then
  rm -f "$TMPDIR/.X11-unix/X0" "$TMPDIR/.X0-lock"
  setsid -f termux-x11 :0 -ac >"$TMPDIR/tx11.log" 2>&1 </dev/null
  i=0
  while [ ! -S "$TMPDIR/.X11-unix/X0" ] && [ $i -lt 15 ]; do
    sleep 1
    i=$((i + 1))
  done
  if [ ! -S "$TMPDIR/.X11-unix/X0" ]; then
    echo "x11.sh: Termux:X11 didn't start; see $TMPDIR/tx11.log" >&2
    exit 1
  fi
fi

# One D-Bus session, reused while it answers.
bus=$XDG_RUNTIME_DIR/apps-dbus.sh
unset DBUS_SESSION_BUS_ADDRESS DBUS_SESSION_BUS_PID
[ -f "$bus" ] && . "$bus"
if [ -z "$DBUS_SESSION_BUS_ADDRESS" ] || ! dbus-send --session \
  --dest=org.freedesktop.DBus --type=method_call --print-reply / \
  org.freedesktop.DBus.GetId >/dev/null 2>&1; then
  dbus-launch --sh-syntax >"$bus"
fi

# A window manager: none when Plasma or XFCE already holds :0 (two would fight
# over it), and a single Openbox. Its config is Termux's default plus a rule
# that maximizes normal windows (the app asks for 1200x780), written to
# $TMPDIR at each start.
if ! pgrep -f '^(/usr/bin/)?(plasmashell|xfce4-session|kwin_x11|xfwm4)( |$)' >/dev/null &&
  ! pgrep -f "^($P/bin/)?openbox( |$)" >/dev/null; then
  rc=$TMPDIR/qtmediaplayer-openbox.xml
  sed 's|</applications>|<application class="*" type="normal"><maximized>yes</maximized></application></applications>|' \
    "$P/etc/xdg/openbox/rc.xml" >"$rc"
  XDG_DATA_DIRS=$P/share setsid -f openbox --config-file "$rc" \
    >"$TMPDIR/openbox-apps.log" 2>&1 </dev/null
  sleep 1
fi
am start --user 0 -n com.termux.x11/com.termux.x11.MainActivity >/dev/null 2>&1
exit 0
