#!/usr/bin/env bash
# The app on Wayland (the user, 2026-12-11: "testa no wayland tbm"): sway
# with no screen (wlroots' headless backend), one output of the phone's size,
# software rendering. run.sh's X11 tour drives the app with xdotool, which
# Wayland doesn't have; here the app's own debug bridge drives it and reads
# its state and object tree, grim takes the pictures, and the QML is checked
# as run.sh checks it. Then GammaRay's probe, when given (the user: "no
# wayland você instala o gammaray"), is injected into a second run: its
# result is reported, never fatal.
#
#   wayland.sh <MediaPlayerApp> <out dir> [<gammaray>]
#
# The app must be built with MEDIAPLAYER_DEBUG_BRIDGE (x11.yml's configure).
set -euo pipefail

app=$(realpath "$1")
out=$(realpath -m "$2")
gammaray=${3:-}
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$out"

# A home of its own, as run.sh's, with the same media.
HOME=$(mktemp -d)
export HOME
export XDG_CONFIG_HOME=$HOME/.config XDG_DATA_HOME=$HOME/.local/share
XDG_RUNTIME_DIR=$(mktemp -d)
export XDG_CACHE_HOME=$HOME/.cache XDG_RUNTIME_DIR
chmod 700 "$XDG_RUNTIME_DIR"
"$here/media.sh" "$HOME"

mkdir -p "$XDG_CONFIG_HOME/sway"
cat >"$XDG_CONFIG_HOME/sway/config" <<'EOF'
output HEADLESS-1 resolution 720x1604 scale 1
default_border none
EOF
export WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman
sway -c "$XDG_CONFIG_HOME/sway/config" >"$out/sway.log" 2>&1 &
sway_pid=$!
app_pid=""
cleanup() {
  [ -n "$app_pid" ] && kill "$app_pid" 2>/dev/null || true
  kill "$sway_pid" 2>/dev/null || true
}
trap cleanup EXIT

socket=""
for _ in $(seq 100); do
  socket=$(find "$XDG_RUNTIME_DIR" -maxdepth 1 -name 'wayland-*' ! -name '*.lock' | head -1)
  [ -n "$socket" ] && break
  sleep 0.1
done
if [ -z "$socket" ]; then
  echo "sway never opened its Wayland socket; its log:" >&2
  cat "$out/sway.log" >&2
  exit 1
fi
WAYLAND_DISPLAY=$(basename "$socket")
SWAYSOCK=$(find "$XDG_RUNTIME_DIR" -maxdepth 1 -name 'sway-ipc.*' | head -1)
export WAYLAND_DISPLAY SWAYSOCK
export QT_QPA_PLATFORM=wayland QT_SCALE_FACTOR=2 LIBGL_ALWAYS_SOFTWARE=1

# The debug bridge's token, in the app's data folder (--scratch renames the
# app to "MediaPlayer Scratch"; organization Rocha).
token=wayland-ci-$(head -c 12 /dev/urandom | od -An -tx1 | tr -d ' \n')
mkdir -p "$XDG_DATA_HOME/Rocha/MediaPlayer Scratch"
printf '%s\n' "$token" >"$XDG_DATA_HOME/Rocha/MediaPlayer Scratch/debug-bridge.token"
bridge=http://127.0.0.1:8746/debug

# The app's window in sway's tree, by its process.
wait_window() {
  for _ in $(seq 600); do
    swaymsg -t get_tree 2>/dev/null |
      jq -e --argjson p "$1" '[.. | objects | select(.pid? == $p)] | length > 0' >/dev/null &&
      return 0
    kill -0 "$1" 2>/dev/null || return 1
    sleep 0.1
  done
  return 1
}

step=0
shot() {
  step=$((step + 1))
  grim "$(printf '%s/%02d-%s.png' "$out" "$step" "$1")"
}
get() {
  curl -fsS --max-time 20 -H "Authorization: Bearer $token" "$bridge/$1"
}
bridge_command() {
  curl -fsS --max-time 20 -H "Authorization: Bearer $token" \
    -H 'Content-Type: application/json' -d "$1" "$bridge/command" >/dev/null
  sleep 1.5
}

"$app" --scratch --debug-bridge >"$out/app.log" 2>&1 &
app_pid=$!
if ! wait_window "$app_pid"; then
  echo "The app's window never showed on Wayland; its log:" >&2
  tail -50 "$out/app.log" >&2
  exit 1
fi
sleep 3 # Its first frames.
shot home

for _ in $(seq 50); do
  get state >"$out/state.json" 2>/dev/null && break
  sleep 0.2
done
get tree >"$out/tree.json"
bridge_command '{"name":"drawer"}'
shot drawer
bridge_command '{"name":"home"}'
shot home-again
get state >"$out/state-after.json"

if ! kill -0 "$app_pid" 2>/dev/null; then
  echo "The app was gone before the Wayland run ended; its log:" >&2
  tail -50 "$out/app.log" >&2
  exit 1
fi
kill "$app_pid" 2>/dev/null || true
wait "$app_pid" 2>/dev/null || true
app_pid=""

# The same QML errors run.sh fails on.
errors=$({ grep -E 'qrc:/qt/qml/(MediaPlayer|MediaControls|Config)/[^ ]+\.qml:[0-9]+(:[0-9]+)?: (ReferenceError|TypeError|Error|.*Cannot anchor|.*Unable to assign|.*Cannot assign|.*Binding loop|.*is not a function|.*is not defined)' "$out/app.log" || true; } | sort | uniq -c)
if [ -n "$errors" ]; then
  echo "The app's QML failed at run time on Wayland:" >&2
  echo "$errors" >&2
  exit 1
fi
echo "Wayland: the app ran, its tree and state are in $out"

# GammaRay: the probe injected by its launcher, listening for a client.
if [ -n "$gammaray" ]; then
  "$gammaray" --self-test >"$out/gammaray-self-test.log" 2>&1 || true
  "$gammaray" --inject-only --listen tcp://127.0.0.1:11732 \
    "$app" --scratch >"$out/gammaray.log" 2>&1 &
  launcher=$!
  probe=no
  for _ in $(seq 600); do
    if ss -ltn 'sport = :11732' | grep -q 11732; then
      probe=yes
      break
    fi
    sleep 0.1
  done
  sleep 2
  app_pid=$(pgrep -n -f "$app --scratch" || true)
  [ -n "$app_pid" ] && wait_window "$app_pid" && shot gammaray
  kill "$launcher" 2>/dev/null || true
  [ -n "$app_pid" ] && kill "$app_pid" 2>/dev/null || true
  app_pid=""
  if [ "$probe" = yes ]; then
    echo "GammaRay: its probe is in the app (listening on 11732)" | tee "$out/gammaray-result.txt"
  else
    echo "::warning::GammaRay: the probe never listened; see gammaray.log in x11-shots/wayland" |
      tee "$out/gammaray-result.txt"
  fi
else
  echo "::warning::GammaRay didn't build: no probe to inject" | tee "$out/gammaray-result.txt"
fi
