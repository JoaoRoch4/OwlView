#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# Android Studio, the whole IDE (the user, 2026-12-20: "Instala o Android
# Studio inteiro logo"), for the cloud sessions' setup; the workflows, which
# never used it, stopped installing it on 2026-12-23. Google's Linux archive
# at a pinned version, checked against
# the SHA-256 the download page publishes, unpacked into <dest>/android-studio.
# A finished install leaves `.owlview-version` there, and a second run with
# the same version does nothing. The IDE brings its own JetBrains Runtime
# (jbr/) and runs on any Linux; the app's build doesn't need it (Gradle and
# the SDK make the APK), it is there to open the project (docs/android-studio.md).
#
#   .github/android-studio.sh /opt
#
# A newer version: its name, folder and SHA-256 from
# https://developer.android.com/studio (the Linux .tar.gz).
set -euo pipefail

dest=${1:?usage: android-studio.sh <dest>}
version=2026.2.3.7  # Rabbit 3 | 2026.2.3 Patch 1
name=android-studio-rabbit3-patch1-linux.tar.gz
sha256=f2f7667e61226e0550d41f3382cd3da68774464b99146d5daa2e744bfda9cad9
url=https://edgedl.me.gvt1.com/android/studio/ide-zips/$version/$name

home=$dest/android-studio
if [ "$(cat "$home/.owlview-version" 2>/dev/null)" = "$version" ]; then
  echo "android-studio: $version already in $home"
  exit 0
fi
work=$(mktemp -d "${TMPDIR:-/tmp}/android-studio.XXXXXX")
trap 'rm -rf "$work"' EXIT
curl -fsSL --retry 3 -o "$work/$name" "$url"
echo "$sha256  $work/$name" | sha256sum -c --quiet -
rm -rf "$home"
mkdir -p "$dest"
tar -xzf "$work/$name" -C "$dest"
test -x "$home/bin/studio" || test -x "$home/bin/studio.sh"
echo "$version" >"$home/.owlview-version"
echo "android-studio: $version in $home"
