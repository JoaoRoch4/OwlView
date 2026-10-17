#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# Builds the linux preset in a Claude Code cloud container (Ubuntu, x86_64),
# from nothing: the system packages Qt needs, Qt 6.12.0 from aqt in /opt/qt,
# then configure, build and qmllint. The phone can't build for an x86 PC, so
# Termux's agents ask a cloud session to run this (CLAUDE.md, "Linux build
# from the phone").
#
#   linux/cloud-build.sh            # set up if needed, build, lint
#   linux/cloud-build.sh --smoke    # also open the app on Xvfb, play a test
#                                   # video and save a screenshot
#
# Ends with a summary; exits non-zero at the first failing step.
set -euo pipefail

QT_VERSION=6.12.0
QT_ROOT=/opt/qt
QT_DIR="$QT_ROOT/$QT_VERSION/gcc_64"
SOURCE_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$SOURCE_DIR/build-linux"
WORK_DIR="${TMPDIR:-/tmp}/cloud-build"
SMOKE=0
[[ "${1:-}" == "--smoke" ]] && SMOKE=1

step() { printf '\n== %s\n' "$*"; }
started=$SECONDS

step "System packages"
packages=(cmake ninja-build g++ git python3-pip libgl-dev libegl-dev
  libxkbcommon-dev libfontconfig1-dev libvulkan-dev libxcb-cursor0
  libxkbcommon-x11-0)
((SMOKE)) && packages+=(xvfb openbox xdotool imagemagick ffmpeg)
missing=()
for package in "${packages[@]}"; do
  dpkg -s "$package" >/dev/null 2>&1 || missing+=("$package")
done
if ((${#missing[@]})); then
  apt-get update -qq
  DEBIAN_FRONTEND=noninteractive apt-get install -y -qq "${missing[@]}" \
    >/dev/null
  echo "installed: ${missing[*]}"
else
  echo "all there"
fi

step "Qt $QT_VERSION in $QT_DIR"
if [[ -f "$QT_DIR/lib/cmake/Qt6Multimedia/Qt6MultimediaConfig.cmake" ]]; then
  echo "already installed"
else
  python3 -m pip install --user --break-system-packages -q aqtinstall
  python3 -m aqt install-qt linux desktop "$QT_VERSION" linux_gcc_64 \
    -m qtmultimedia qtimageformats -O "$QT_ROOT" >/dev/null
  echo "installed"
fi

cd "$SOURCE_DIR"
echo "branch $(git rev-parse --abbrev-ref HEAD) at $(git rev-parse --short HEAD)"

step "Configure (fmt and reflect-cpp are cloned on the first run)"
mkdir -p "$BUILD_DIR"
configure_log="$BUILD_DIR/configure.log"
cmake --preset linux -DCMAKE_PREFIX_PATH="$QT_DIR" >"$configure_log" 2>&1 \
  || { tail -40 "$configure_log"; exit 1; }

step "Build"
build_log="$BUILD_DIR/build.log"
cmake --build --preset linux >"$build_log" 2>&1 \
  || { grep -E 'error|FAILED' "$build_log" | head -40; exit 1; }
warnings=$(grep -c 'warning:' "$build_log" || true)
echo "warnings: $warnings"
((warnings == 0)) || grep 'warning:' "$build_log" | head -20

step "QML lint"
lint_log="$BUILD_DIR/qmllint.log"
cmake --build "$BUILD_DIR" --target all_qmllint >"$lint_log" 2>&1 \
  || { grep -iE 'warning|error' "$lint_log" | grep -v locale | head -40; exit 1; }
echo "clean"

if ((SMOKE)); then
  step "Smoke test on Xvfb"
  mkdir -p "$WORK_DIR/home/Videos" "$WORK_DIR/home/.config"
  video="$WORK_DIR/home/Videos/test.mp4"
  [[ -f "$video" ]] || ffmpeg -loglevel error -y -f lavfi \
    -i testsrc2=size=1280x720:rate=30:duration=10 -c:v libx264 \
    -pix_fmt yuv420p "$video"
  # The file holds "$HOME" itself; Qt expands it.
  # shellcheck disable=SC2016
  printf 'XDG_VIDEOS_DIR="$HOME/Videos"\n' \
    >"$WORK_DIR/home/.config/user-dirs.dirs"
  export DISPLAY=:98
  Xvfb :98 -screen 0 1280x800x24 >/dev/null 2>&1 &
  xvfb=$!
  sleep 1
  openbox >/dev/null 2>&1 &
  wm=$!
  sleep 1
  HOME="$WORK_DIR/home" XDG_CONFIG_HOME="$WORK_DIR/home/.config" \
    LANG=C.UTF-8 "$BUILD_DIR/MediaPlayerApp" --scratch "$video" \
    >"$WORK_DIR/app.log" 2>&1 &
  app=$!
  sleep 6
  import -window root "$WORK_DIR/smoke.png"
  alive=1
  kill -0 "$app" 2>/dev/null || alive=0
  kill "$app" "$wm" "$xvfb" 2>/dev/null || true
  qml_errors=$(grep -cE '\.qml:[0-9]+' "$WORK_DIR/app.log" || true)
  echo "app running after 6 s: $alive; QML errors in its log: $qml_errors"
  echo "screenshot: $WORK_DIR/smoke.png, log: $WORK_DIR/app.log"
  ((alive && qml_errors == 0)) || { head -30 "$WORK_DIR/app.log"; exit 1; }
fi

step "Done in $((SECONDS - started)) s"
echo "binary: $BUILD_DIR/MediaPlayerApp"
