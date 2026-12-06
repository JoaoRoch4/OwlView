#!/data/data/com.termux/files/usr/bin/bash
# The termux presets' build inside termux-docker (aarch64, on GitHub's arm64
# runner): the same Termux, Qt and vcpkg triplet as the phone, so the cloud
# makes what ./buildApk.py -t makes there (.github/workflows/build-termux.yml).
#
#   build.sh <preset>
#
# The repository is mounted at ~/qtmobilemedia and the caches at ~/ci-cache
# (vcpkg's binary archives, its tool, ccache), which the workflow keeps
# between runs. Writes ~/ci-cache/out/MediaPlayerApp-<preset>.tar.gz.
set -euo pipefail

# termux-exec, as Termux's login turns it on: scripts name /bin/sh and
# /usr/bin/env, which Termux doesn't have (vcpkg's bootstrap, its ports). It
# only rewrites the exec calls of a process started with it loaded, so the
# script starts itself again that way.
if [ -z "${LD_PRELOAD:-}" ]; then
  for lib in libtermux-exec-ld-preload.so libtermux-exec.so; do
    if [ -f "$PREFIX/lib/$lib" ]; then
      LD_PRELOAD=$PREFIX/lib/$lib exec bash "$0" "$@"
    fi
  done
fi
echo "LD_PRELOAD=${LD_PRELOAD:-none}"

preset=$1
source_dir=$HOME/qtmobilemedia
cache=$HOME/ci-cache

echo "==> Termux's packages"
# yes dies of SIGPIPE once pkg is done: not a failure under pipefail.
(yes || true) | pkg update -o Dpkg::Options::=--force-confnew >/dev/null
pkg install -y x11-repo >/dev/null
grep -v '^#' "$source_dir/.github/termux/packages.txt" | xargs pkg install -y \
  >/dev/null
qmake6 -query QT_VERSION


# The presets' toolchain file: Termux's ~/vcpkg, at the commit the phone's
# is (.github/vcpkg-commit), its tool built from source (-musl: the bootstrap's
# download is a glibc binary) and kept in the cache.
echo "==> vcpkg"
commit=$(cat "$source_dir/.github/vcpkg-commit")
# The whole history without the files' contents (blobless, as build-apk.yml
# clones it): the manifest's baseline is another commit of it, which vcpkg
# reads with git show.
if [ ! -d "$HOME/vcpkg/.git" ]; then
  git clone -q --filter=blob:none https://github.com/microsoft/vcpkg \
    "$HOME/vcpkg"
fi
git -C "$HOME/vcpkg" checkout -q "$commit"
if [ -x "$cache/vcpkg-tool/vcpkg" ]; then
  cp "$cache/vcpkg-tool/vcpkg" "$HOME/vcpkg/vcpkg"
else
  (cd "$HOME/vcpkg" && bash ./bootstrap-vcpkg.sh -musl -disableMetrics)
  mkdir -p "$cache/vcpkg-tool"
  cp "$HOME/vcpkg/vcpkg" "$cache/vcpkg-tool/vcpkg"
fi

export VCPKG_BINARY_SOURCES="clear;files,$cache/vcpkg-archives,readwrite"
export VCPKG_DISABLE_METRICS=1
export CCACHE_DIR=$cache/ccache CCACHE_MAXSIZE=2G
mkdir -p "$cache/vcpkg-archives" "$CCACHE_DIR"

cd "$source_dir"
echo "==> configure ($preset)"
# The presets compile with the phone's ~/llvm-23 (JoaoRoch4/termux-llvm), which
# publishes no release this image could fetch: Termux's own clang here, given
# on the command line, which wins over the preset's cache variables. No
# auto-format either: the presets' CLANG_FORMAT is ~/llvm-23's, as the -ci
# presets turn it off for another clang-format.
cmake --preset "$preset" -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DMEDIAPLAYER_AUTO_FORMAT=OFF
echo "==> build ($preset)"
ccache --zero-stats >/dev/null
cmake --build --preset "$preset" -j "$(nproc)"
ccache --show-stats | head -12

# The executable alone: the QML modules and image plugins are static, and Qt
# is Termux's own on the phone.
# Every termux preset builds in build/build-<preset> (CMakePresets.json).
build_dir=build/build-$preset
mkdir -p "$cache/out"
tar -C "$build_dir" -czf "$cache/out/MediaPlayerApp-$preset.tar.gz" MediaPlayerApp
ls -l "$cache/out"
