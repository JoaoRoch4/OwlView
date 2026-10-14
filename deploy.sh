#!/bin/bash
# Builds the APK in native Termux, signs it with the debug key, installs it on
# the phone with adb and opens it. Run from the Fedora container.
set -e
cd "$(dirname "$0")"
H=/data/data/com.termux/files/home
PKG=com.example.qtmediaplayer
APK=build/android-build/MediaPlayerApp-signed.apk
TMP_APK=_qtmediaplayer.apk # in Download, so the installer can read it
# Termux's am, which works without Shizuku; native jobs need a clean PATH for it.
am_start() {
  native bash -c "PATH=/data/data/com.termux/files/usr/bin:/system/bin am start -n $PKG/org.qtproject.qt.android.bindings.QtActivity" 2>&1
}

native bash -c "cmake --preset android && cmake --build --preset android && \
  apksigner sign --ks $H/.android/debug.keystore --ks-pass pass:android --key-pass pass:android \
    --out $APK build/android-build/build/outputs/apk/release/android-build-release-unsigned.apk"

# Install with the SDK's adb (Termux's android-tools), paired over wireless
# debugging; `native --adb` connects it and finds the port. Without it, fall back to rish, then to
# Android's installer.
if serial=$(native --adb); then
  native bash -c "PATH=/data/data/com.termux/files/usr/bin:/system/bin; \
    adb -s $serial install -r $APK && \
    adb -s $serial shell am start -n $PKG/org.qtproject.qt.android.bindings.QtActivity"
  exit 0
fi

cp "$APK" ~/Download/$TMP_APK
if timeout 20 rish -c true >/dev/null 2>&1; then
  rish -c "cp /sdcard/Download/$TMP_APK /data/local/tmp/ && rm /sdcard/Download/$TMP_APK && \
    pm install -r /data/local/tmp/$TMP_APK; rm -f /data/local/tmp/$TMP_APK"
  am_start
  exit 0
fi

# Shizuku is down: Android's installer asks the user to tap Install. Wait for
# the app to exist by trying to open it, for up to 3 minutes.
echo "Shizuku is down: tap Install on the phone."
native bash -c "PATH=/data/data/com.termux/files/usr/bin:/system/bin termux-open /storage/emulated/0/Download/$TMP_APK"
for i in $(seq 1 60); do
  if ! am_start | grep -q -E 'Error|does not exist'; then
    rm -f ~/Download/$TMP_APK
    echo "Installed and opened."
    exit 0
  fi
  sleep 3
done
echo "Not installed after 3 minutes; the APK is still in ~/Download/$TMP_APK." >&2
exit 1
