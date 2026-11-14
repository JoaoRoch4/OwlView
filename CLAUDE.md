# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

**The full history** (every component's narrative, what was measured or checked and when, why each decision was made) is in `done.md` (section "O CLAUDE.md antigo", the file as it stood on 2026-11-10 before it was trimmed, after the finished TODO items). Search it (`grep -n`) when you need the details of a component, a past bug or a decision; don't load it whole. Add new long narratives to `docs/`, not here: this file must stay under 40k characters.

## What this is

Media player for Android in Qt Quick (Qt 6.12, Qt Multimedia with its FFmpeg backend). It started as Qt's media player demo (qtdoc v6.12.0, `examples/demos/mediaplayer`, imported unchanged in the first commit `96d3fbe`). App `com.example.qtmediaplayer`, "Media Player"; on GitHub as `JoaoRoch4/qtmobilemedia` (private, `origin`). BSD-3-Clause; `src/reduce/` is MIT; the own FFmpeg LGPL-2.1-or-later; LibRaw is linked statically (`LGPL-2.1-only OR CDDL-1.0`: before publishing, its sources and objects go along, or CDDL applies). The launcher icon uses the Qt logo (a trademark: check Qt's guidelines before publishing).

Pending work and what is left to check on the phone: `TODO.md` (Portuguese); what was finished, moved out of it: `done.md`. Handoffs in `docs/handoff/`; build-speed notes in `docs/otimizacoes-2026-10-25.md`.

## Where you are: phone or PC

- **The phone (OPPO A5, Android 16):** the project lives in the Fedora container on Termux as `~/QtMediaPlayer`; builds run in **native Termux** (`native …`, Termux's Qt 6.12, NDK r30, vcpkg). Everything below about `buildApk.py` assumes this.
- **The Fedora PC (`~/qtmobilemedia`):** builds the APK with the `pc-*` presets or `./buildApk.py` (its `on_pc()` mode); the build, signing and adb-over-Tailscale workflow is the `pc-build` skill (`.claude/skills/pc-build/`). Never sign with `~/keys/joao.jks`.
- **Android Studio (the PC):** debug variant only (`com.example.qtmediaplayer.debug`), never the release package; setup and workflow in `docs/android-studio.md`.

## Commands

**The project's scripts live in the project** (the user's rule): `buildApk.py`, `deploy.sh`, `run-termux.sh`, `qml-preview.sh` and `x11.sh` call nothing outside this folder except installed tools.

```sh
./buildApk.py              # build (native Termux), sign, install with adb, open
./buildApk.py -C           # build, then the checks (a finding stops before installing)
./buildApk.py --usage      # every option and example (-g cloud, -x max optimization, -D debuggable, -E/-W the ELF/exe, ...)
```

Only to build: `native sh -c 'cmake --preset android && cmake --build --preset android -j 3'`.

**Tests** (`tests/`, a CMake project of its own; one Qt Test executable per `tst_<name>.cpp`, built with the app sources it needs and a `ThumbService` stub in `tests/stubs/`):
- The user wants them run **in the cloud**, not on the phone (slow and hot): push, then read the `Tests` run (`.github/workflows/tests.yml`, on pushes touching `src/`, `tests/` or the workflow; by hand `gh workflow run tests.yml --ref main`).
- `tests/CMakePresets.json` has only `termux` and `ci` (no PC preset): on the PC, use the cloud.
- On the phone, natively from `tests/`: `cmake --preset termux && cmake --build --preset termux && ctest --preset termux` (into `build-tests/`); one test: `ctest --preset termux -R <name>`.
- New C++ logic comes with its test first (how to add one, and a moc gotcha: `tests/CLAUDE.md`).

**`buildapk/` tests:** `python3 -m unittest discover -s buildapk/tests -t .` (never a bare `tests`: that is the CMake project).

**One C++ file:** `clangd --check=<file> --check-locations=false` must print no diagnostic (needs a native configure and build for `compile_commands.json` and the generated sources).

**Cloud workflows:** `.github/workflows/build-apk.yml` (the unsigned APK as artifact `MediaPlayerApp-unsigned`, preset `android-ci-max`; then `all_qmllint` and `clang-tidy`, `continue-on-error`: read those steps' logs). `gh workflow run build-apk.yml --ref <branch> -f lint_only=true` lints only; `-f tidy_fix=true` uploads mechanical fixes as `tidy-fixes.patch`. A failed run is one `--cloud` won't take. A push sometimes starts no run: `gh workflow run build-apk.yml --ref main`.

## buildApk.py and the `buildapk/` package

- Internals (one class per file, pyright strict, `--exe`, front and worker, the steps and the boost, the checks): `buildapk/CLAUDE.md`. The checks (`-C`/`-k`) run only on request, never by default (the user's choice).
- **After any change to `buildApk.py` or `buildapk/`, Claude recompiles the ELF** (the user: "sempre que mudar recompila igual cpp"): `python3 buildapk/build_elf.py` (on the phone: Nuitka in `buildapk/.venv`, about 5 min, run natively, `./buildApk-termux`; on the PC: `buildapk/.venv-linux`, `./buildApk-linux`; either way it tests the `.new` file before it takes the old one's place, and clears Nuitka's folder first). The worker runs the ELF only while it is newer than every source.
- **Release key:** Termux's `~/.android/release.keystore` and its password in `~/.android/release.pass`, in no repository (the cloud's APK is unsigned; it is signed here). Without them the app can never be updated again. Never fall back to the debug key. The debuggable APK (`-D`) is another package (`.debug` suffix), with Termux's `~/.android/debug.keystore`. On `INSTALL_FAILED_UPDATE_INCOMPATIBLE`, **never uninstall** by itself: that loses the playlists, positions and settings (no `run-as` on a release build) and the grants.
- **Install:** `adb install -r` (Termux's adb); adb connected through `native --adb`, `--port`, mDNS through a Fedora adb server on 5038, else the prompt; without adb through `rish` (`pm install`). Never Android's installer (Play Protect), never switch wireless debugging on (drops Shizuku). adb down is always told (a line, a loud notification and a voice).
- **Logs:** `logs/buildApk-<preset>-<date>.log` (newest 20); `-v` puts Gradle at info and writes `logs/maven-<preset>.txt`; `--cloud` keeps the run's log in `logs/cloud-<run>.log`. App logs: `./buildApk.py --log`, or `adb -s "$(native --adb)" logcat -s Qt qt.multimedia`, or `rish -c 'logcat -s Qt qt.multimedia'`.

## Build configuration

- **Presets** (`CMakePresets.json`): the `pc-*` ones take their paths from `~/.config/environment.d/qtmediaplayer.conf` (`QT_BASE=/opt/Qt/6.12.0`, the official installer's), pin the official NDK `30.0.16248370`, and turn `MEDIAPLAYER_AUTO_FORMAT` off (the PC's clang-format is 22, Termux's 21.1.8). `pc-android-debug` signs with the PC's own debug key, not Termux's. `~/vcpkg` must contain the manifest's baseline (`git merge --ff-only origin/master` if vcpkg says "no version database entry").
- **minSdk 36, NDK r30** (the user's choice: the app is for their phone). `ANDROID_PLATFORM android-36` in the presets; vcpkg triplet `triplets/arm64-android36.cmake` (static, `c++_shared`; FFmpeg built shared by a per-port override); host triplet `arm64-termux` from Termux's `~/vcpkg-triplets`. NDK r30 is patched by `~/android-sdk/termux-patch-ndk.sh` (rerun when Termux's clang changes version).
- **Versions** (the latest stable of each, the user's rule): AGP 9.4.1, Gradle 9.8.1 (`android/gradle/wrapper/`), compile SDK `android-37.1` and build-tools 37.0.0 pinned, target SDK 37, JDK 25 for Gradle (the APK's Java target 17). Bumping one means the same number in Termux's SDK, `CMakeLists.txt` or the presets, and `build-apk.yml`.
- **vcpkg:** the toolchain is Termux's `~/vcpkg/scripts/buildsystems/vcpkg.cmake`, chainloading Qt's. Baseline from the builtin registry (no network). A library only counts once `CMakeLists.txt` links it.
- **Own FFmpeg:** `ports/ffmpeg/` overlays vcpkg's, shared, TLS through mbedTLS; its five `lib*.so` overwrite Qt Multimedia's in the APK. KDAB's OpenSSL serves only Qt's own TLS. Details and why: `ports/ffmpeg/CLAUDE.md`.
- **Faster builds:** PCH on `MediaPlayerApp` only (Qt, std and `rfl/json.hpp` headers; **never a project header**); QML compiled to bytecode only unless `MEDIAPLAYER_QML_AOT`; ccache (`CCACHE_BASEDIR`, `-fno-pch-timestamp`); `-gline-tables-only`. No unity build (anonymous-namespace helpers share names). **Every `src/<name>.cpp` whose header has `Q_OBJECT` ends with `#include "moc_<name>.cpp"  // IWYU pragma: keep`** (a new one too).
- `QT_ANDROID_LEGACY_PACKAGING TRUE`: youtubedl-android runs `libpython.so` as a process from the native library dir.

## Architecture

**Rule (the user's): QML is for UI and I/O only.** Anything that decides something (what plays next, saving and restoring, positions, orientation, thumbnails, sorting, layout) lives in C++, exposed to QML as models, properties, invokables and signals. QML shows things, binds them, and passes taps on.

**QML modules:** `MediaPlayer/` (window, drawers, home screen, menus, dialogs), `MediaControls/` (the playback bar), `Config/` (theme, colors, sizes). Adding a QML file or icon: list it in its module's `CMakeLists.txt` (`QML_FILES`/`RESOURCES`); the source tree's `qmldir` files are stale and unused. C++ QML types are in the executable's module `io.qt.filenameprovider` (the demo's name, kept).

**The core** (`main.cpp`, `Main.qml` as the hub, playlists, `PlayerSession`, `StateFile`, `ThumbService`, the list layouts, downloads, conversions, the Java side): `src/CLAUDE.md`. Every saved list goes through `StateFile`; **never write to disk or `fsync` on the GUI thread**: that caused the ANRs of 2026-10-18.

**QML is strongly typed** (the user's rule): what C++ hands QML is typed, never a map (value types with `Q_GADGET` + `QML_VALUE_TYPE`, `FINAL` members, a defaulted `operator==`); every `Q_PROPERTY` is `FINAL`; enum parameters of invokables named with their class; QML enums start with a capital. In QML: no `var` properties, every function annotated, no default parameters, no `for…of`, no local arrow functions called later. qmllint's compiler category must stay clean (one line is exempt: `// qmllint disable compiler` on the seek bubble's `mapToItem`).

**UI conventions:** Material style, dark (`#121212`; **no pure black anywhere**, the user's rule), the highlight grey `#9E9E9E`. Icons in pairs `X.svg`/`X_Dark.svg` (`Config.iconName()`). The designs come from the user's Claude Design handoffs (README sections referenced in commits).

## Image Board Helper (the userscript)

The user's userscript for Gelbooru-style boorus (`JoaoRoch4/ImageBoardHelper`, `~/projects/ImageBoardHelper`; Firefox for Android + Violentmonkey) sends videos to this app since its 1.14.0 (2026-11-13; branch `qtmediaplayer-app` until merged). Three buttons in a video post's ☰ menu, all one `intent://` link the browser hands Android:

- **The contract:** `ACTION_VIEW` on the http(s) video link, `type=video/*`, `package=com.example.qtmediaplayer`, extra `S.com.example.qtmediaplayer.extra.MODE` = `play` (▶ Media Player), `download` (⬇ App) or `reduce` (⚡ 1080p, shown only past 1920×1088). It lands on the manifest's **BROWSABLE** stream-link filter, the only kind Firefox opens (the share aliases aren't BROWSABLE). `S.android.intent.extra.TITLE` and `l.position` (ms) ride along, not read yet. A change to the extra's name or values goes in both repositories together.
- **Here:** `PlayerActivity.EXTRA_MODE`/`viewMode()` (an unknown value plays), `onNewIntent` → `fetch(link, reduce)` → `OpenWith::downloadRequested(link, reduce)`; a cold start reads it through `OpenWith::startDownload()`/`startReduce()`, and `startUrl()` doesn't play it. `Main.qml`'s `downloadShared(link, reduce)` → `DownloadManager::download()` or `downloadAndReduce()` (the flag is kept in `downloads.json`) → `saved(file, reduce)` → `ReduceManager::reduceIfHeavy()` queues the conversion into the own folder without asking, once ThumbService measures it past the decoder (`offerIfHeavy()` still asks for the other downloads). The engine reads local files only, so a link is always downloaded first.
- **Referer:** an intent can't carry the site as Referer, which rule34's fast video host wants, so the script sends the origin host (slower). **Planned** (agreed 2026-11-13, not started): an HTTP server in the app on `127.0.0.1` with a token, which the script calls through `GM_xmlhttpRequest` (download with the site's Referer, convert, progress, without leaving the browser), its API typed in TypeScript on the script's side; the intent stays the fallback when the app isn't running.
- Not yet checked on the phone (Wireless debugging was off; the cloud build hit `startup_failure`).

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

- Check a Qt API in the Qt 6.12 docs search (`qt-development-skills`) before relying on memory; `qmlls-lsp@local` stays at user scope (phone only).
- GitHub Actions with the Claude GitHub App: `claude.yml` (`@claude` in an issue or PR) and `claude-code-review.yml` (an automatic review of every PR; spends subscription usage and Actions minutes). The action trusts only workflow files identical to `main`'s.
- GitHub Copilot CLI (`copilot`) can serve as an advisor: Plan mode, "Act only as an advisor. Do not edit files.", never approve its modification commands. `.github/copilot-instructions.md` is older than this file.
