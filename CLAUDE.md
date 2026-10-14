# CLAUDE.md

Media player for Android in Qt Quick (Qt 6.12, Qt Multimedia with its FFmpeg backend). It started as Qt's media player demo, imported unchanged from qtdoc v6.12.0 (`examples/demos/mediaplayer`, first commit), so `git diff 96d3fbe` shows everything changed since. The QML lives in three modules: `MediaPlayer/` (the window, menus, popups), `MediaControls/` (the playback bar) and `Config/` (colors and sizes). `main.cpp` and `filenameprovider.h` are the C++ side. BSD-3-Clause, per the SPDX headers and `LICENSES/BSD-3-Clause.txt`.

The app is `com.example.qtmediaplayer`, named "Media Player" (`QT_ANDROID_PACKAGE_NAME` and `QT_ANDROID_APP_NAME` in `CMakeLists.txt`), so it installs apart from Qt's demo (`org.qtproject.example.MediaPlayerApp`).

## Build, install and open

Builds run only in **native Termux** (see the "Qt for Android (APK)" row in `~/CLAUDE.md`). From the Fedora container:

```sh
~/QtMediaPlayer/deploy.sh
```

It does four things:
- builds natively through `native`, with the CMake preset `android` (`build/`, target `apk`, via Gradle);
- signs the release APK with Termux's `apksigner` and the debug key (`build/android-build/MediaPlayerApp-signed.apk`);
- installs it with `adb install` (Termux's adb, paired over wireless debugging; `native --adb` connects it and finds the port). Without adb it falls back to `rish` (`pm install`), and with Shizuku down too, to Android's installer, waiting up to 3 minutes for the user to tap Install;
- opens the app (`adb shell am start`, or Termux's `am`).

To only build: `native sh -c 'cmake --preset android && cmake --build --preset android'`.

- The APK is about 90 MB, mostly FFmpeg's libraries from the Qt Multimedia archive.
- Logs: `rish -c 'logcat -s Qt qt.multimedia'`, which needs Shizuku.

## Changes from the demo

- **Launcher icon:** the Qt logo (`android/res/drawable-nodpi/qt_logo.png`, from qtdeclarative's Gallery example) over a white backing in its outline, so its transparent letters come out white, with a play badge on its bottom-right corner, on the app's navy (`#09102B`). It is an adaptive icon (`mipmap-anydpi/ic_launcher.xml`, minSdk 28), and the themed (monochrome) layer is a ring around a play triangle. Set through `QT_ANDROID_PACKAGE_SOURCE_DIR` and `QT_ANDROID_APP_ICON`. The Qt logo is The Qt Company's trademark: fine on the user's own phone, but check Qt's trademark guidelines before publishing.
- **Popups on a phone:** the playlist and settings popups have an implicit width of 380, wider than the phone's 360dp, so their left side was cut off; `Main.qml` caps them at the window's width less 10.
- **Full screen:** the window and the controls' translucent band are black in full screen (navy otherwise).
- **Video gestures** (`MediaPlayer/VideoGestures.qml`), the same as the Image Board Helper's player (its `installVideoGestures` and `installModalSwipe`, same times and distances):
  - holding the video plays it at 2× while the finger stays down; it does nothing when paused;
  - a tap closes an open overlay, brings hidden controls back, or else plays or pauses. It acts once no second tap has followed within 300 ms;
  - a double tap on the left or right third jumps 5 s back or forward; in the centre it toggles full screen;
  - a quick swipe sideways plays the next file (to the left) or the previous one (to the right); a swipe down leaves full screen.

  In full screen, presses on the bottom strip covered by the controls are left to them. The 2× goes through the `playbackRate` binding (`gestures.held`), so the rate picked in the controls comes back on release.
- **Playlist:** a tap on a file plays it, even with shuffle on, and closes the list. The demo had no tap on its rows, only the trash button.

## Known issue

With a tall (portrait) video, the playback bar is pushed down and its bottom row is cut off at the screen edge. A wide video fits. Seen on the phone on 2026-10-14 in the demo build, before this project existed.

## Formatting and clangd

The C/C++ rule in `~/CLAUDE.md` applies here.
- **Format:** the C++ is in Google style (`.clang-format`; the reformat is its own commit). Format with `clang-format -i main.cpp filenameprovider.h`.
- **clangd:** the preset exports `build/compile_commands.json`, which clangd finds by itself. It exists only after a native configure and build, which also generate the AUTOMOC and `qmltyperegistrations` sources.
- **Check:** `clangd --check=<file> --check-locations=false` must print no diagnostic.
