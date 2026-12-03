# QtMediaPlayer Copilot instructions

`CLAUDE.md` at the root is the source of truth for this repository (commands,
rules, architecture); read it first. `done.md` holds the full history (what was
built, checked and why), `TODO.md` the pending work (Portuguese). This file is a
summary of `CLAUDE.md` and must not contradict it.

## Where builds run

- **The phone** (Fedora container on Termux): builds run in **native Termux**
  through `native`, with Termux's Qt 6.12, NDK r30 and Termux's own vcpkg.
- **The Fedora PC** (`~/qtmobilemedia`): builds the APK with the `pc-android`
  presets (Qt 6.12.0 in `/opt/Qt`, paths from
  `~/.config/environment.d/qtmediaplayer.conf`); the APK is signed there with
  the release key. Tests still run on GitHub Actions.

## Build and validation

```sh
./buildApk.py              # build, sign with the release key, install with adb, open
./buildApk.py -g           # GitHub Actions builds origin/main; only sign + install here
./buildApk.py -t           # Termux:X11 build (Linux, Termux's Qt)
./buildApk.py -x           # max optimization (ThinLTO, -O3, QML compiled to C++)
./buildApk.py -D           # debuggable APK (package com.rocha.owlview.debug)
./buildApk.py -C           # build, then the checks (pyright, qmllint, clangd, clang-tidy, analyzer)
./buildApk.py -k -o TEXT   # checks only, on files whose path holds TEXT
./buildApk.py --usage      # every option (one letter each; they combine)

# Configure and build only (phone).
native sh -c 'cmake --preset android && cmake --build --preset android -j 3'

# One C++ file: must print no diagnostic.
clangd --check=src/media/playback/playersession.cpp --check-locations=false

# Format (Google style): every build runs it; alone:
native cmake --build build --target format
```

- **Tests** (`tests/`, its own CMake project, one Qt Test per `tst_<name>.cpp`):
  run in the cloud (`gh workflow run tests.yml --ref main`, or push). On the
  phone from `tests/`: `cmake --preset termux && cmake --build --preset termux
  && ctest --preset termux` (one test: `-R <name>`). New C++ logic comes with
  its test. No raw string literals in a `tst_*.cpp`.
- `buildapk/` tests: `python3 -m unittest discover -s buildapk/tests -t .`.
  `buildapk/` is one class per file, pyright strict; after changing it, rebuild
  the ELF with `python3 buildapk/build_elf.py`.
- Cloud APK: `.github/workflows/build-apk.yml` (preset `android-ci-max`,
  unsigned artifact; also `qmllint` and `clang-tidy` steps, read their logs).
- The temperature guard stops at 90 °C (`--force` overrides). The APK is signed
  with the **release key** kept only on the phone; never fall back to the debug
  key, and never uninstall the app on a signature mismatch (it loses the user's
  playlists and positions).

## Architecture

**QML is for UI and I/O only**: anything that decides something lives in C++,
exposed as models, properties, invokables and signals.

- QML modules: `MediaPlayer/` (window, drawers, home screen, dialogs),
  `MediaControls/` (playback bar), `Config/` (theme). C++ QML types are in the
  module `io.qt.filenameprovider`.
- `Main.qml` is the hub: the only `MediaPlayer`, the video output, the bar, the
  drawers, the home screen, and the C++ objects wired together.
- `PlaylistLibrary` (several playlists) → `PlaylistModel` (one playlist).
  `PlayerSession` plays the library's playing playlist: loading and resuming
  (`PositionBook`), pictures, links through `LinkResolver` (yt-dlp), shape,
  full screen and orientation, the media notification.
- Saved state goes through `StateFile` (reflect-cpp JSON written off the GUI
  thread); QSettings only for small preferences (`Preferences`). Never write to
  disk on the GUI thread.
- `ThumbService` makes and caches thumbnails (WebP, served as
  `image://thumb/…`); `TileLayout` lays out the drawers, `HomeFeed`,
  `HomeStream` and `MasonryLayout` the home screen; `MediaIndex` walks the
  storage.
- `ReduceManager` + `src/reduce/` convert videos past the hardware decoder to
  1080p; `DownloadManager` downloads with yt-dlp; `FileActions` is the item
  menu.
- Android Java in `android/src/com/example/qtmediaplayer/` (activity,
  foreground services, pickers); C++ calls it through `QJniObject`, or
  `src/android/jnicall.h` when the Java exception matters.
- The app ships its own FFmpeg (vcpkg, overlay in `ports/ffmpeg/`) in place of
  Qt Multimedia's, with TLS through mbedTLS. **No OpenSSL in the APK** since
  2026-11-14 (curl uses mbedTLS, yt-dlp brings its own): do not add KDAB's
  OpenSSL back, and do not put BoringSSL in FFmpeg or curl (breaks
  `CURLOPT_CAPATH` for Android's CAs).
- Only the port's own files go in `ports/<port>/`: vcpkg hashes every file in
  the folder into the port's ABI, so editing even a note there rebuilds FFmpeg
  everywhere. Notes about a port live in `ports/CLAUDE.md`.

## Nested CLAUDE.md files (read when working in that folder)

- `src/CLAUDE.md`: the C++ core in detail (lists, `PlayerSession`, `StateFile`,
  `ThumbService`, `ReduceManager`, `ScriptBridge`/`BridgeServer`, `DebugBridge`,
  the Java side).
- `tests/CLAUDE.md`: new test = `add_qt_test(<name> <app sources…>)` in
  `tests/CMakeLists.txt`; screen tests use `tests/ui/uiharness.{h,cpp}`
  (`find()` by `objectName`, `tap()`, `hold()`, `drag()`: real
  `mousePress`/stepped `mouseMove`/`mouseRelease`, never one jump); wait with
  `QTRY_*` or `QSignalSpy`, never a fixed `qWait`.
- `buildapk/CLAUDE.md`: the build script's package (front and worker, steps,
  checks, `--exe`).
- `ports/CLAUDE.md`: the FFmpeg overlay and TLS decisions.

## Project conventions

- Add each new QML file or resource to its module's `CMakeLists.txt`
  (`QML_FILES` or `RESOURCES`); each module's `qmldir` is generated by the build.
- QML is strongly typed: typed value types (`Q_GADGET` + `QML_VALUE_TYPE`)
  instead of maps, every `Q_PROPERTY` `FINAL`, no `var` properties, every QML
  function annotated. qmllint (`MaxWarnings=0`, compiler category on) must stay
  clean.
- C++: Google style; no `reinterpret_cast` (use `std::bit_cast` for C API
  casts); a `src/<name>.cpp` whose header has `Q_OBJECT` ends with
  `#include "moc_<name>.cpp"  // IWYU pragma: keep`; the PCH never holds a
  project header.
- Keep OpenGL ES: MediaCodec frames need `ExternalOES` textures; Vulkan shows
  the video area red.
- Dark Material theme, no pure black (`#121212`), grey highlight `#9E9E9E`.
- Developer options: `--scratch`, `--rhi=<api>`, `--sw-decode`, `--browse`; a
  release APK gets them through the intent extra `devArgs`.
