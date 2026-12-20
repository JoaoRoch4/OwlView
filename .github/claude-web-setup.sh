#!/bin/bash
# OwlView: the Android APK's toolchain, as .github/workflows/build-apk.yml has it.
# The setup script of a Claude Code on the web environment (paste it in the
# environment's settings): the same toolchain, plus X11 and OpenGL (Mesa)
# for the app's screens.
# Build: . /opt/owlview/env.sh; GITHUB_ACTIONS=true cmake --preset android-ci-debug
set -eu
R=${OWLVIEW_PREFIX:-/opt}
O=$R/owlview
NDK=30.0.16248370 QT=6.12.1 VCPKG=9a5dfef5d1a0438a7d24856a85bd60f309d355e9
export DEBIAN_FRONTEND=noninteractive

# The Ubuntu packages: clang 23 (the phone's LLVM, from apt.llvm.org), JDK 25
# for Gradle, X11 with Mesa's software OpenGL for the app's screens, and what
# tests.yml and x11.yml install. The list is the repository's own
# (.github/apt/claude-web.txt), installed again only when it changes.
c=$(. /etc/os-release && echo "$VERSION_CODENAME")
if [ ! -f /etc/apt/sources.list.d/llvm-23.list ]; then
  curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key >/etc/apt/trusted.gpg.d/apt.llvm.org.asc
  echo "deb https://apt.llvm.org/$c/ llvm-toolchain-$c-23 main" >/etc/apt/sources.list.d/llvm-23.list
fi
list=
for d in OwlView "$(dirname "$0")/.."; do
  [ -f "$d/.github/apt/claude-web.txt" ] && list=$d/.github/apt/claude-web.txt && break
done
if [ -n "$list" ]; then
  if ! cmp -s "$list" /var/lib/owlview-apt.txt; then
    apt-get update -qq
    apt-get install -y -qq --no-install-recommends $(sed 's/#.*//' "$list" | xargs) >/dev/null
    cp "$list" /var/lib/owlview-apt.txt
  fi
else
  echo "no OwlView checkout here: the Ubuntu packages were not installed" >&2
fi
export JAVA_HOME=/usr/lib/jvm/java-25-openjdk-amd64
# Android SDK: platform 37.2, build-tools 37.0.0, NDK r30.
S=$R/android-sdk
if [ ! -d "$S/ndk/$NDK" ] || [ ! -d "$S/build-tools/37.0.0" ]; then
  mkdir -p "$S/cmdline-tools" && cd "$S/cmdline-tools"
  curl -fsSLo clt.zip https://dl.google.com/android/repository/commandlinetools-linux-16111833_latest.zip
  rm -rf latest cmdline-tools && unzip -q clt.zip && mv cmdline-tools latest && rm clt.zip && cd - >/dev/null
  yes | "$S/cmdline-tools/latest/bin/sdkmanager" --licenses >/dev/null 2>&1 || true
  "$S/cmdline-tools/latest/bin/sdkmanager" "platforms;android-37.2" "build-tools;37.0.0" \
    "ndk;$NDK" platform-tools >/dev/null 2>&1
  test -d "$S/ndk/$NDK"
fi

# Qt for Android with the desktop Qt as its host (androiddeployqt, qmlcachegen...),
# straight from download.qt.io by the repository's .github/qt-download.py, no aqt
# (the user, 2026-12-20: "faz o OwlView parar de usar o AQT"). Ubuntu has no Qt
# 6.12.1 of its own, so the desktop Qt comes from there too (the workflows'
# Fedora container takes dnf's).
for d in OwlView "$(dirname "$0")/.."; do
  if [ -x "$d/.github/qt-download.py" ]; then
    python3 "$d/.github/qt-download.py" "$QT" "$R/Qt" android >/dev/null
    python3 "$d/.github/qt-download.py" "$QT" "$R/Qt" desktop >/dev/null
    break
  fi
done
test -x "$R/Qt/$QT/gcc_64/bin/androiddeployqt"

# Android Studio, the whole IDE (the user, 2026-12-20: "Instala o Android
# Studio inteiro logo"), in $R/android-studio by the repository's script. No
# emulator: these machines have no KVM.
for d in OwlView "$(dirname "$0")/.."; do
  if [ -x "$d/.github/android-studio.sh" ]; then
    "$d/.github/android-studio.sh" "$R" >/dev/null
    break
  fi
done

# vcpkg at the phone's commit (.github/vcpkg-commit).
if [ "$(git -C "$R/vcpkg" rev-parse HEAD 2>/dev/null)" != "$VCPKG" ]; then
  [ -d "$R/vcpkg/.git" ] || git clone -q --filter=blob:none https://github.com/microsoft/vcpkg "$R/vcpkg"
  git -C "$R/vcpkg" checkout -q "$VCPKG"
  "$R/vcpkg/bootstrap-vcpkg.sh" -disableMetrics >/dev/null
fi

# The proxy refuses GitHub's tarballs of other repositories but lets git
# through: vcpkg gets them rebuilt by git archive (it checks the SHA-512).
mkdir -p "$O"
cat >"$O/vcpkg-fetch.sh" <<'EOF'
#!/bin/sh
# vcpkg's asset source (X_VCPKG_ASSET_SOURCES=x-script): <url> <sha512> <dst>.
url=$1 sha=$2 dst=$3
t=$(mktemp -d) && trap 'rm -rf "$t"' EXIT
ok() { [ "$(sha512sum <"$1" | cut -d' ' -f1)" = "$sha" ] && mv "$1" "$dst"; }
case $url in
https://github.com/*/archive/*.tar.gz)
  p=${url#https://github.com/}; repo=${p%%/archive/*}; ref=${p#*/archive/}; ref=${ref%.tar.gz}
  git -C "$t" init -q && git -C "$t" fetch -q --depth 1 "https://github.com/$repo" "$ref" || exit 1
  # The prefix is GitHub's own spelling of the name, whatever the URL's.
  name=${repo#*/}; r=$(echo "$ref" | tr / -)
  case $name in ffmpeg) names="FFmpeg" ;; *) names="$name" ;; esac
  for n in $names; do for pre in "$n-$r" "$n-${r#v}" "$n-${r#V}"; do
    git -C "$t" archive --format=tar --prefix="$pre/" FETCH_HEAD | gzip -cn >"$t/a" && ok "$t/a" && exit 0
  done; done ;;
https://github.com/*/commit/*.patch*)
  p=${url#https://github.com/}; repo=${p%%/commit/*}; c=${p#*/commit/}; c=${c%%.patch*}
  git -C "$t" init -q && git -C "$t" fetch -q --depth 2 "https://github.com/$repo" "$c" || exit 1
  for o in --full-index ""; do
    git -C "$t" format-patch -1 --stdout --no-signature $o "$c" >"$t/a" && ok "$t/a" && exit 0
  done ;;
*) curl -fsSL --retry 3 -o "$t/a" "$url" && ok "$t/a" && exit 0 ;;
esac
exit 1
EOF
chmod 755 "$O/vcpkg-fetch.sh"

cat >"$O/env.sh" <<EOF
# OwlView's Android build (the cloud environment's setup script wrote this).
export ANDROID_HOME=$S ANDROID_SDK_ROOT=$S ANDROID_NDK_HOME=$S/ndk/$NDK
export QT_ROOT_DIR=$R/Qt/$QT/android_arm64_v8a QT_HOST_PATH=$R/Qt/$QT/gcc_64
export QT_HOST_PATH_CMAKE_DIR=$R/Qt/$QT/gcc_64/lib/cmake
export VCPKG_ROOT=$R/vcpkg VCPKG_DISABLE_METRICS=1 VCPKG_FORCE_SYSTEM_BINARIES=1
export X_VCPKG_ASSET_SOURCES="x-script,$O/vcpkg-fetch.sh {url} {sha512} {dst}"
export JAVA_HOME=$JAVA_HOME CCACHE_NOHASHDIR=1
export CCACHE_SLOPPINESS=pch_defines,time_macros,include_file_mtime,include_file_ctime
export STUDIO_HOME=$R/android-studio
export PATH=$S/cmdline-tools/latest/bin:$S/platform-tools:$R/android-studio/bin:\$PATH
EOF
grep -qF "$O/env.sh" ~/.bashrc || echo "[ -f $O/env.sh ] && . $O/env.sh" >>~/.bashrc

# The NDK's clang 21 gives way to clang 23, with the repository's own script.
for d in OwlView; do
  if [ -x "$d/.github/ndk-llvm.sh" ]; then
    "$d/.github/ndk-llvm.sh" "$S/ndk/$NDK" /usr/lib/llvm-23 >/dev/null && break
  fi
done
echo "OwlView toolchain ready: . $O/env.sh"
