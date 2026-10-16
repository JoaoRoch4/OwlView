# QtMediaPlayer Copilot instructions

## Build and validation

Build work runs in native Termux through `native`, not inside the Fedora
container.

```sh
# Configure, build, sign, install, and launch on the phone.
./buildApk.py

# Produce the signed APK without installing or launching it.
./buildApk.py --no-install

# Build for Termux:X11 instead (Termux's Qt, Linux, build-termux/) and open it
# there; run-termux.sh opens an existing build.
./buildApk.py --termux

# Configure and build only.
native sh -c 'cmake --preset android && cmake --build --preset android'

# Lint all QML modules after configuring.
native cmake --build build --target all_qmllint

# Check one changed C++ file with the generated compilation database.
clangd --check=src/playersession.cpp --check-locations=false

# Format the C++ sources.
clang-format -i src/*.cpp src/*.h
```

`CMakePresets.json` targets the arm64 Android Qt 6.12 toolchain and produces
`build/compile_commands.json`. Its `CMAKE_TOOLCHAIN_FILE` is the `vcpkg.cmake`
of Termux's own vcpkg (`~/vcpkg` in Termux's home, not the Fedora container's),
which chainloads Qt's `qt.toolchain.cmake` and builds the libraries in
`vcpkg.json` for the `arm64-android` triplet with the NDK into
`build/vcpkg_installed`. A library from `vcpkg.json` still needs
`find_package` and `target_link_libraries` in `CMakeLists.txt`.
`buildApk.py` is the standard device workflow: it checks the battery
temperature, cleans `build/` when its toolchain is not the preset's, runs
`vcpkg install` when the manifest changed, retries Android's intermittent
`ld.lld` pointer-tag failure once, signs with the debug key, and installs
through adb or Shizuku. Use `--force` only to override its 42 C temperature
guard.

## Architecture

`MediaPlayerApp` is the Qt executable. Its QML UI is split into `MediaPlayer`,
`MediaControls`, and `Config` modules; `main.cpp` loads `MediaPlayer/Main.qml`
and supplies the initial URL and media-file filters. `Main.qml` owns the sole
`QMediaPlayer`, video output, controls, and overlays, then connects the C++
types exposed to QML.

Keep application decisions in C++ and QML limited to presentation, bindings,
and forwarding taps:

- `PlaylistModel` is the playlist `QAbstractListModel`; it owns ordering,
  shuffle/loop navigation, and persistent playlist state.
- `PlayerSession` owns loading, next/previous playback, saved positions,
  folder discovery, orientation, and keeping the screen on.
- `Thumbnailer` runs Android metadata/thumbnail extraction on a worker thread.
- `MediaInfo` turns media, decoder, and renderer data into preworded sections
  for the QML settings panel.

The Android package is `com.example.qtmediaplayer`. For Android builds,
`CMakeLists.txt` bundles KDAB's prebuilt OpenSSL libraries because Qt's FFmpeg
backend needs them to stream HTTPS media.

## Project conventions

- Add each new QML file or resource to its module's `CMakeLists.txt`
  (`QML_FILES` or `RESOURCES`); generated `qmldir` files under `build/` are the
  ones CMake uses. Do not rely on the stale source-tree `qmldir` files.
- C++ follows Google style through the root `.clang-format`. Keep QML lint
  clean: `.qmllint.ini` sets `MaxWarnings=0`.
- The Android MediaCodec path requires OpenGL ES `ExternalOES` textures.
  Preserve OpenGL for hardware video playback; Vulkan renders the UI but not
  MediaCodec frames.
- For isolated developer experiments, `main.cpp` supports `--scratch`,
  `--rhi=<api>`, and `--sw-decode`. A release APK receives these through the
  Android intent extra `devArgs`, not `am start` application arguments.
