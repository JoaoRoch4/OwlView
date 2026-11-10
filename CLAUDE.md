# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

**The full history** (every component's narrative, what was measured or checked and when, why each decision was made) is in `done.md` (section "O CLAUDE.md antigo", the file as it stood on 2026-11-10 before it was trimmed, after the finished TODO items). Search it (`grep -n`) when you need the details of a component, a past bug or a decision; don't load it whole. Add new long narratives to `docs/`, not here: this file must stay under 40k characters.

## What this is

Media player for Android in Qt Quick (Qt 6.12, Qt Multimedia with its FFmpeg backend). It started as Qt's media player demo (qtdoc v6.12.0, `examples/demos/mediaplayer`, imported unchanged in the first commit `96d3fbe`). App `com.example.qtmediaplayer`, "Media Player"; on GitHub as `JoaoRoch4/qtmobilemedia` (private, `origin`). BSD-3-Clause; `src/reduce/` is MIT; the own FFmpeg LGPL-2.1-or-later; LibRaw is linked statically (`LGPL-2.1-only OR CDDL-1.0`: before publishing, its sources and objects go along, or CDDL applies). The launcher icon uses the Qt logo (a trademark: check Qt's guidelines before publishing).

Pending work and what is left to check on the phone: `TODO.md` (Portuguese); what was finished, moved out of it: `done.md`. Handoffs in `docs/handoff/`; build-speed notes in `docs/otimizacoes-2026-10-25.md`.

## Where you are: phone or PC

- **The phone (OPPO A5, Android 16):** the project lives in the Fedora container on Termux as `~/QtMediaPlayer`; builds run in **native Termux** (`native …`, Termux's Qt 6.12, NDK r30, vcpkg). Everything below about `buildApk.py` assumes this.
- **The Fedora PC (`~/qtmobilemedia`):** builds the APK with the `pc-*` presets (below); no `buildApk.py`, no `native`. First `set -a; . ~/.config/environment.d/qtmediaplayer.conf; set +a` (the graphical session loads it by itself), then `cmake --preset pc-android && cmake --build --preset pc-android` (about 75 s from scratch with the vcpkg libraries cached). The APK comes out unsigned (`build/android-build/build/outputs/apk/release/android-build-release-unsigned.apk`) and is signed on the PC with the release key, copied from Termux on 2026-11-10 (the user's request; `~/.android/release.keystore` and `release.pass`, mode 600, in no repository, same SHA-256 on both): `apksigner sign --ks ~/.android/release.keystore --ks-key-alias release --ks-pass file:$HOME/.android/release.pass --out <signed> <unsigned>` (`~/Android/Sdk/build-tools/37.0.0/apksigner`), then `adb install -r`. adb reaches the phone over Tailscale from anywhere: `adb connect 100.91.24.11:<port>`, the wireless-debugging port `adb mdns services` shows (it changes when wireless debugging restarts; never toggle it). On 2026-11-10 the installed app turned out to be signed with a third key (`~/keys/joao.jks`, SHA-256 `a54725fd…`); the user had it uninstalled and the release-signed APK installed, so the release key rules again. The rest of Phase A (`docs/superpowers/specs/2026-10-19-pc-workflow-design.md`, `docs/superpowers/plans/2026-10-20-pc-workflow-fase-a.md`) isn't done: no `buildPc.py`, no emulator presets.

## Commands

**The project's scripts live in the project** (the user's rule): `buildApk.py`, `deploy.sh`, `run-termux.sh`, `qml-preview.sh` and `x11.sh` call nothing outside this folder except installed tools.

```sh
./buildApk.py              # build (native Termux), sign, install with adb, open
./buildApk.py -l           # ... then follow the app's logcat
./buildApk.py -g           # cloud: GitHub Actions builds origin/main, here only sign+install
./buildApk.py -t           # Termux:X11 build (Linux, Termux's Qt, GStreamer), opened by run-termux.sh
./buildApk.py -p           # live QML preview on Termux:X11 (qmlpreview swaps saved .qml files)
./buildApk.py -x           # --max-optimization: ThinLTO, -O3, QML compiled to C++ (build-max/)
./buildApk.py -D           # the debuggable APK (com.example.qtmediaplayer.debug, debug key, build-debug/)
./buildApk.py -C           # build, then the checks (a finding stops before installing)
./buildApk.py -k [-o TEXT] # checks only, on the build as it is, narrowed to paths holding TEXT
./buildApk.py -xkNa -o ytdlp   # only the readable AST of src/ytdlp.cpp
./buildApk.py -K / -T      # stop the newest run / follow its log again
./buildApk.py --usage      # all options and examples (every option has a letter; they combine: -bxl)
```

Only to build: `native sh -c 'cmake --preset android && cmake --build --preset android -j 3'`.

**Tests** (`tests/`, a CMake project of its own; one Qt Test executable per `tst_<name>.cpp`, built with the app sources it needs and a `ThumbService` stub in `tests/stubs/`):
- The user wants them run **in the cloud**, not on the phone (slow and hot): push, then read the `Tests` run (`.github/workflows/tests.yml`, on pushes touching `src/`, `tests/` or the workflow; by hand `gh workflow run tests.yml --ref main`).
- On the phone, natively from `tests/`: `cmake --preset termux && cmake --build --preset termux && ctest --preset termux` (into `build-tests/`); one test: `ctest --preset termux -R <name>`.
- New C++ logic comes with its test first. A new test is `add_qt_test(<name> <app sources…>)` in `tests/CMakeLists.txt`.
- No raw string literals (`R"(…)"`) in a `tst_*.cpp`: Termux's moc then found no `Q_OBJECT` class and the link failed.

**`buildapk/` tests:** `python3 -m unittest discover -s buildapk/tests -t .` (never a bare `tests`: that is the CMake project).

**One C++ file:** `clangd --check=<file> --check-locations=false` must print no diagnostic (needs a native configure and build for `compile_commands.json` and the generated sources).

**Cloud workflows:** `.github/workflows/build-apk.yml` (the unsigned APK as artifact `MediaPlayerApp-unsigned`, preset `android-ci-max`; then `all_qmllint` and `clang-tidy`, `continue-on-error`: read those steps' logs). `gh workflow run build-apk.yml --ref <branch> -f lint_only=true` lints only; `-f tidy_fix=true` uploads mechanical fixes as `tidy-fixes.patch`. A failed run is one `--cloud` won't take. A push sometimes starts no run: `gh workflow run build-apk.yml --ref main`.

## buildApk.py and the `buildapk/` package

- `buildApk.py` at the root is only a launcher (`buildapk.runner.main(root)`, which `chdir`s to the root). The code is `buildapk/`, **one class per file** (the user's rule); `common.py` stays plain functions. Map and steps in `buildapk/__init__.py`'s docstring. Python stdlib only, **pyright strict** (`pyrightconfig.json`).
- **After any change to `buildApk.py` or `buildapk/`, Claude recompiles the ELF** (the user: "sempre que mudar recompila igual cpp"): `python3 buildapk/build_elf.py` (Nuitka in `buildapk/.venv`, about 5 min; it tests `./buildApk-termux.new` before it takes `./buildApk-termux`'s place, and clears Nuitka's folder first). The worker runs the ELF only while it is newer than every source.
- **Front and worker:** what the user starts is the front (the terminal's part: the adb port prompt, `--cloud`'s `gh`, pyright), which starts the worker (`--native-rerun --run-log <log>`) in native Termux in a session of its own and follows its log with `tail -F`. Ctrl+C sends SIGTERM to the worker's process group (through Termux's Python `os.killpg`, never dash's `kill`). The worker detaches from the terminal (`detach_from_terminal()`, skipped when already a session leader). Only the container's run may prompt for the adb port: the native re-run's stdin is a tmux pane nobody types in.
- Steps, in order: battery temperature check (stops at 90 °C unless `-f`); **boost** (battery saver off, ColorOS high performance on, the user's apps and every Firefox suspended; never Termux and its add-ons, Shizuku, Claude, ProtonVPN, Bitwarden, the messengers, the home screen, the keyboard, whatever plays sound; undone in `unboost` even on failure, state in `.buildApk-boost.json`, `-u` undoes a dead run's); clean (`-c`, or by itself when `build/` was configured with another toolchain); vcpkg install (only when its manifests or `CMakePresets.json` changed); configure (only without a cache or when the presets changed); a `java` step (JDK, Gradle, Maven settings); build (jobs = one per 700 MB free, 2 to 4: Ninja's default of 10 got Termux killed by lmkd; retries once on `ld.lld`'s random "Pointer tag … was truncated"); sign; install; open.
- **Release key:** Termux's `~/.android/release.keystore` and its password in `~/.android/release.pass`, in no repository (the cloud's APK is unsigned; it is signed here). Without them the app can never be updated again. Never fall back to the debug key. The debuggable APK (`-D`) is another package (`.debug` suffix), with Termux's `~/.android/debug.keystore`. On `INSTALL_FAILED_UPDATE_INCOMPATIBLE`, **never uninstall** by itself: that loses the playlists, positions and settings (no `run-as` on a release build) and the grants.
- **Install:** `adb install -r` (Termux's adb); adb connected through `native --adb`, `--port`, mDNS through a Fedora adb server on 5038, else the prompt; without adb through `rish` (`pm install`). Never Android's installer (Play Protect), never switch wireless debugging on (drops Shizuku). adb down is always told (a line, a loud notification and a voice).
- **Checks** (`-C`/`-k`; on request, not by default, the user's choice): pyright strict (in the container; Termux has none), qmllint (`all_qmllint_json`, `.qmllint.ini`: `MaxWarnings=0`, the compiler category on; only "Member X of Y can be shadowed" passes), and on C++ `clangd --check`, `clang-tidy` (with `--checks=-clang-analyzer-*`) and `clang-check --analyze` (the analyzer runs once, there). Files at once follow free memory (`check_jobs()`, 1 to 3); Gradle's daemons are stopped first; each result is saved as it comes in `<build>/lint/state.json`, keyed by the command and the dates of the file and the headers it includes. `--ast`, `--ir`, `--asm`, `--doc` (Doxygen) on request.
- **Logs:** `logs/buildApk-<preset>-<date>.log` (newest 20); `-v` puts Gradle at info and writes `logs/maven-<preset>.txt`; `--cloud` keeps the run's log in `logs/cloud-<run>.log`. App logs: `./buildApk.py --log`, or `adb -s "$(native --adb)" logcat -s Qt qt.multimedia`, or `rish -c 'logcat -s Qt qt.multimedia'`.

## Build configuration

- **Presets** (`CMakePresets.json`): `android` (`build/`), `android-debug` (`build-debug/`, `-O0 -g`), `android-max` (`build-max/`: ThinLTO with a cache in `build-max/thinlto-cache`, `-O3 -mtune=cortex-a73`, `--icf=all`, `MEDIAPLAYER_QML_AOT`), `termux`/`termux-max`/`termux-preview` (Termux's Qt as a Linux app, triplet `arm64-termux`), `android-ci`/`android-ci-max` (the cloud, every path from the environment), `pc-android`/`pc-android-debug`/`pc-android-max` (the PC, in `build/`, `build-debug/`, `build-max/`; hidden base `pc-base`): the phone's three with paths from `~/.config/environment.d/qtmediaplayer.conf` (`QT_BASE=/opt/Qt/6.12.0`, the official installer's, `ANDROID_HOME`, `VCPKG_ROOT`, `ANDROID_OPENSSL_ROOT`), the official NDK `30.0.16248370` pinned, host triplet `x64-linux`, ThinLTO with 16 jobs in `-max`, and `MEDIAPLAYER_AUTO_FORMAT` off (the PC's clang-format is 22, Termux's 21.1.8). `pc-android-debug` signs with the PC's own debug key, not Termux's. `~/vcpkg` must contain the manifest's baseline (`git merge --ff-only origin/master` if vcpkg says "no version database entry").
- **minSdk 36, NDK r30** (the user's choice: the app is for their phone). `ANDROID_PLATFORM android-36` in the presets; vcpkg triplet `triplets/arm64-android36.cmake` (static, `c++_shared`; FFmpeg built shared by a per-port override); host triplet `arm64-termux` from Termux's `~/vcpkg-triplets`. NDK r30 is patched by `~/android-sdk/termux-patch-ndk.sh` (rerun when Termux's clang changes version).
- **Versions** (the latest stable of each, the user's rule): AGP 9.4.1, Gradle 9.8.1 (`android/gradle/wrapper/`), compile SDK `android-37.1` and build-tools 37.0.0 pinned, target SDK 37, JDK 25 for Gradle (the APK's Java target 17). Bumping one means the same number in Termux's SDK, `CMakeLists.txt` or the presets, and `build-apk.yml`.
- **vcpkg:** the toolchain is Termux's `~/vcpkg/scripts/buildsystems/vcpkg.cmake`, chainloading Qt's. Baseline from the builtin registry (no network). Libraries: `fmt`, `reflectcpp`, `curl` (over mbedTLS), `libwebp`, `libavif`+dav1d, `libjxl`, LibRaw, and `ffmpeg`. A library only counts once `CMakeLists.txt` links it.
- **Own FFmpeg:** vcpkg's `ffmpeg` overlaid by `ports/ffmpeg/` (with `--enable-asm` for arm64 Android, and a `mbedtls` feature vcpkg's port lacks: `--enable-mbedtls`; bump the copy with vcpkg's port and carry both over), shared, with dav1d, vpx, xml2, zlib, and its TLS through **mbedTLS** (2026-11-10, the user's request: BoringSSL was asked for first, but FFmpeg 9's configure needs OpenSSL's `DTLS_get_data_mtu`, which BoringSSL lacks; mbedTLS is FFmpeg's own supported backend and the one curl already uses, built in statically: `libavformat.so` went from 8.0 to 3.7 MB, no OpenSSL left in vcpkg). Its five `lib*.so` go in `QT_ANDROID_EXTRA_LIBS` and overwrite Qt Multimedia's (same names and ABI, `LIBAVCODEC_63`), so Qt's FFmpeg plugin loads them unchanged.
- **OpenSSL:** KDAB's prebuilt `libssl_3.so`/`libcrypto_3.so` (`ANDROID_OPENSSL_ROOT`, commit `b71f147`), now only for Qt's own TLS backend (`qopensslbackend`); FFmpeg's https no longer uses them (checked 2026-11-10: an https MP4 played on the phone through mbedTLS).
- **Faster builds:** PCH on `MediaPlayerApp` only (Qt, std and `rfl/json.hpp` headers; **never a project header**); QML compiled to bytecode only unless `MEDIAPLAYER_QML_AOT`; ccache (`CCACHE_BASEDIR`, `-fno-pch-timestamp`); `-gline-tables-only`. No unity build (anonymous-namespace helpers share names). **Every `src/<name>.cpp` whose header has `Q_OBJECT` ends with `#include "moc_<name>.cpp"  // IWYU pragma: keep`** (a new one too).
- `QT_ANDROID_LEGACY_PACKAGING TRUE`: youtubedl-android runs `libpython.so` as a process from the native library dir.

## Architecture

**Rule (the user's): QML is for UI and I/O only.** Anything that decides something (what plays next, saving and restoring, positions, orientation, thumbnails, sorting, layout) lives in C++, exposed to QML as models, properties, invokables and signals. QML shows things, binds them, and passes taps on.

**QML modules:** `MediaPlayer/` (window, drawers, home screen, menus, dialogs), `MediaControls/` (the playback bar), `Config/` (theme, colors, sizes). Adding a QML file or icon: list it in its module's `CMakeLists.txt` (`QML_FILES`/`RESOURCES`); the source tree's `qmldir` files are stale and unused. C++ QML types are in the executable's module `io.qt.filenameprovider` (the demo's name, kept).

**The core:**
- `main.cpp` makes the singletons that live before the engine (`ThumbService`, `MediaIndex`, `Preferences`), passes `source` (a URL to play) and `browse` to `MediaPlayer/Main.qml`, and reads developer options (`--rhi=<api>`, `--sw-decode`, `--scratch` (separate settings), `--browse`; on the release APK pass them as `--es devArgs "…"`).
- `Main.qml` is the hub: it owns the only `MediaPlayer`, the `VideoOutput` (inside a clipping frame with `PinchZoom` and `VideoGestures`), the playback bar, the drawers, the home screen (last, above the player) and the C++ objects below, and wires them together.
- `PlaylistLibrary` (several playlists, `playlists.json`) → `PlaylistModel` (one playlist, its entries, current/last/top, shuffle and loop order). Actions from the UI (a tap, open, add) go to the playlist **on show**; next/previous/end of media stay in the one that **plays**.
- `PlayerSession` plays the library's playing playlist on the `MediaPlayer`: load and resume (seeks only after `LoadedMedia`: Qt 6.12's FFmpeg backend drops earlier seeks), pictures shown in the video's place, links through `LinkResolver` (yt-dlp), video shape → full screen and orientation, keep-screen-on, the heavy-video prompt, the media notification. Positions in `PositionBook` (`positions.json`).
- **Persistence:** every saved list goes through `StateFile` (dirty mark → snapshot on the GUI thread → reflect-cpp JSON + `QSaveFile` on a thread of its own; `rfl::DefaultIfMissing` on read; an unreadable file kept as `<name>.bad`). QSettings keeps only small preferences (`Preferences`, views, sort). **Never write to disk or `fsync` on the GUI thread**: that caused the ANRs of 2026-10-18.
- `ThumbService`: thumbnails as a virtual texture. Facts (shape, length, fps) in `thumbs/v3/facts.json`; pictures as WebP at 640/256/128 px in `thumbs/v4/`; served to QML as `image://thumb/<base64url>` by an async provider; one decoder thread, newest request first, cancelled when scrolled away. Previews (`ScenePreview`, `SeekPreview`) borrow its decoder. A new cache format is a new `vN` folder.
- **Lists:** drawers lay out through `TileLayout` (rows model; views Masonry, Double row, List) over `PlaylistSearch`/`FileBrowser`; the home screen through `HomeFeed` → `HomeStream` (paged models) and `MasonryLayout` (the Image Board Helper's masonry, only on-screen tiles as rows). Layout models have `active` bound to visibility: hidden lists hold no rows. `MemoryCare` gives memory back when a drawer closes or the app leaves the screen.
- `MediaIndex` walks the storage's media folders (3 deep) on a thread for `HomeFeed`. `FileBrowser` lists folders on worker threads (`QDirListing`, or one `ContentResolver` query per folder for `content://` trees such as Termux's home).
- `ReduceManager` + `src/reduce/` (VideoReducer's engine, its snake_case kept): videos past the hardware decoder (beyond 1920×1088 or 1080p60) converted to a 1080p H.264 MP4 through MediaCodec, one at a time, with a foreground service.
- `DownloadManager` (yt-dlp through youtubedl-android, its own thread, `DownloadService`), `FileActions` (the item menu's actions), `OpenWith` (`ACTION_VIEW`, share sheet), `MediaInfo` (the Info card).
- **Android side:** Java in `android/src/com/example/qtmediaplayer/` (`PlayerActivity`, the foreground services `PlaybackService`/`DownloadService`/`ReduceService`, `TreePicker`, `HeifDecoder`, `YtDlpLines`). C++ reaches it through `QJniObject`, or through `src/jnicall.h` (`jni::call`) when the Java exception matters (`QJniObject` logs and clears it). Image formats past Qt's are static plugins of the app: `qavif`, `qjxl`, `qraw`, `qheif`.

**QML is strongly typed** (the user's rule): what C++ hands QML is typed, never a map (value types with `Q_GADGET` + `QML_VALUE_TYPE`, `FINAL` members, a defaulted `operator==`); every `Q_PROPERTY` is `FINAL`; enum parameters of invokables named with their class; QML enums start with a capital. In QML: no `var` properties, every function annotated, no default parameters, no `for…of`, no local arrow functions called later. qmllint's compiler category must stay clean (one line is exempt: `// qmllint disable compiler` on the seek bubble's `mapToItem`).

**UI conventions:** Material style, dark (`#121212`; **no pure black anywhere**, the user's rule), the highlight grey `#9E9E9E`. Icons in pairs `X.svg`/`X_Dark.svg` (`Config.iconName()`). The designs come from the user's Claude Design handoffs (README sections referenced in commits).

## Code rules

- **C++ format:** Google style (`.clang-format`); every build formats first (`MEDIAPLAYER_AUTO_FORMAT`): `native cmake --build build --target format`, or `format-check`. A reformat is its own commit. The C/C++ rule in `~/CLAUDE.md` applies.
- **Casts a C API forces** (JNI `jlong` handles, FFmpeg `uint8_t**`, byte buffers): `std::bit_cast<T>(p)`, a comment naming the API when not plain; **no `reinterpret_cast` anywhere**, never `static_cast<T*>(static_cast<void*>(p))`; both sides the same size (`&onLine`, `&frame->data[0]`). Where the API takes bytes, `std::span<const std::byte>`/`std::as_bytes`.
- **clang-tidy:** `.clang-tidy` at the root; `native cmake --build build --target tidy`. The plan: fix the findings, then `WarningsAsErrors` and `MEDIAPLAYER_TIDY_ON_BUILD`.
- AST: `native cmake --build build --target ast`, then `clang-check -ast-dump -ast-dump-filter=<Name> build/ast/src/<file>.ast --`.
- **qmlls:** reads the gitignored `.qmlls.ini` (`buildDir`: `build`, `build/Config`, `build/MediaControls`); go-to-definition into another module lands on the build's copy: edit the source.

## Known issues and don'ts

- **Vulkan: don't.** MediaCodec frames reach the scene graph only as an `ExternalOES` GL texture; under Vulkan the video area is red. OpenGL ES with MediaCodec stays.
- **Qt's accessibility bridge is off** (`QT_ANDROID_DISABLE_ACCESSIBILITY=1` in `PlayerActivity.onCreate`): it blocked Android's main thread on Qt's and caused the rotation ANRs. TalkBack can't read the app.
- **Stale ThinLTO cache:** a `-x` build once linked `AARCH64_AUTH_RELR` relocations Android can't apply (the app died at load). Check with `llvm-readelf -d <so> | grep AUTH` (must print nothing); fix with `-xc`.
- **Silent software fallback:** if MediaCodec isn't available when a video opens, FFmpeg decodes on the CPU without a word (no `c2.qti…` lines in the log; Info says "Software (FFmpeg)").
- Qt for Android has no ICU: `QCollator`'s numeric mode is ignored. Use `naturalCompare()` (`src/naturalorder.h`).
- `android.app.background_running` is set: event loops keep running in the background (downloads, conversions, playback).
- **UI checks without the phone:** the Termux build on a private Xvfb at the phone's size (`Xvfb :99 -screen 0 720x1604x24`, `QT_SCALE_FACTOR=2 -qwindowgeometry 360x802+0+0`, a test `XDG_CONFIG_HOME`, `--scratch`), driven by `xdotool`, captured by `import -window root`. **Never capture the phone's screen or the real Termux:X11** while the user may be on it. Kill test processes through a script file (`pkill -f` natively also sees the container's processes, and a pattern in the command's own text kills that shell).
- Thermal throttling, not priority, caps phone builds; less work (PCH, ccache, bytecode QML) is the gain.

## Claude Code in the repo

- `.claude/settings.json` enables the `design` and `clangd-lsp` plugins; `qmlls-lsp@local` stays at user scope (phone only).
- GitHub Actions with the Claude GitHub App: `claude.yml` (`@claude` in an issue or PR) and `claude-code-review.yml` (an automatic review of every PR; spends subscription usage and Actions minutes). The action trusts only workflow files identical to `main`'s.
- GitHub Copilot CLI (`copilot`) can serve as an advisor: Plan mode, "Act only as an advisor. Do not edit files.", never approve its modification commands. `.github/copilot-instructions.md` is older than this file.
