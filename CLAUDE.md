# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Media player for Android in Qt Quick (Qt 6.12, Qt Multimedia with its FFmpeg backend). It started as Qt's media player demo, imported unchanged from qtdoc v6.12.0 (`examples/demos/mediaplayer`, first commit), so `git diff 96d3fbe` shows everything changed since. The QML lives in three modules: `MediaPlayer/` (the window, menus, popups), `MediaControls/` (the playback bar) and `Config/` (theme and colors). The C++ side, in `src/`, is `main.cpp`, `PlaylistModel`, `PlayerSession` and `MediaInfo` (QML types in the executable's module `io.qt.filenameprovider`, the demo's name, kept) and `Thumbnailer`, which the model uses. BSD-3-Clause, per the SPDX headers and `LICENSES/BSD-3-Clause.txt`.

The app is `com.example.qtmediaplayer`, named "Media Player" (`QT_ANDROID_PACKAGE_NAME` and `QT_ANDROID_APP_NAME` in `CMakeLists.txt`), so it installs apart from Qt's demo (`org.qtproject.example.MediaPlayerApp`). On GitHub as `JoaoRoch4/qtmobilemedia` (private, `origin`; the folder keeps its name).

## Build, install and open

Builds run only in **native Termux** (see the "Qt for Android (APK)" row in `~/CLAUDE.md`). From the Fedora container:

```sh
~/QtMediaPlayer/buildApk.py            # build, sign, install with adb, open
~/QtMediaPlayer/buildApk.py --log      # same, then follow the app's log (Ctrl+C)
```

`buildApk.py` (Python, stdlib only; `deploy.sh` just calls it) times each step:
- **checks** the battery temperature (`termux-battery-status`) and stops at 42 °C or more, unless `--force`;
- **cleans** `build/` with `--clean`, or by itself when `build/` was configured with another toolchain than the preset's (CMake keeps the old one on an existing cache);
- **vcpkg:** checks that Termux's vcpkg and both triplets exist, then runs `vcpkg install` for `vcpkg.json` with the preset's settings into `build/vcpkg_installed`, only when `vcpkg.json`, `vcpkg-configuration.json` or `CMakePresets.json` changed since the last install (a stamp file there);
- **configures** (`cmake --preset android`) only when `build/` has no cache or `CMakePresets.json` changed since;
- **builds** natively through `native`: C++, QML, androiddeployqt and Gradle (target `apk`). It retries once when `ld.lld` dies with Android's random "Pointer tag … was truncated";
- **signs** with Termux's `apksigner` and the debug key (`build/android-build/MediaPlayerApp-signed.apk`); `--no-install` stops here;
- **installs** with `adb install -r` (Termux's adb), then prints `versionName` and `lastUpdateTime`. When adb isn't connected it connects it: `native --adb` (an existing connection, or the port found through `rish`), then `--port`, then the ports announced over mDNS (asked of a Fedora adb server of its own on port 5038, since Termux's adb has no mDNS), then, run from a terminal, it opens Developer options on the phone and asks for the port. Without adb it installs through `rish` (`pm install`). It never opens Android's installer, which calls Play Protect, and never switches wireless debugging on (that restarts adbd and drops Shizuku): with neither adb nor Shizuku it stops and says so;
- **opens** the app (`am start`), unless `--no-run`.

Checked 2026-10-15: after touching `main.cpp`, 179 s from compile to the app open (build 158 s).

To only build: `native sh -c 'cmake --preset android && cmake --build --preset android'`.

QML lint: `native cmake --build build --target all_qmllint`, from this directory, after a configure. It runs Termux's `qmllint` on each module; `.qmllint.ini` sets `MaxWarnings=0`, so any warning fails (only `IdShadowsMember` is off). Clean on 2026-10-15. There are no tests.

- **vcpkg** (since 2026-10-16): `vcpkg.json` lists C++ libraries (`fmt`, `reflectcpp`). `vcpkg-configuration.json` takes their versions from the builtin registry, i.e. the git history of Termux's `~/vcpkg` itself, at baseline `617ef1c` (an ancestor of its checkout): no network when nothing needs downloading. It was a git registry on GitHub at first (what `vcpkg new` writes), which fetched `microsoft/vcpkg` at every CMake run, about 20 s each. The preset's `CMAKE_TOOLCHAIN_FILE` is the `vcpkg.cmake` of **Termux's** `~/vcpkg` (built from source, see `~/CLAUDE.md`), which chainloads Qt's `qt.toolchain.cmake` (`VCPKG_CHAINLOAD_TOOLCHAIN_FILE`) and installs the manifest at every CMake run into `build/vcpkg_installed` (log in `build/vcpkg-manifest-install.log`). Target triplet `arm64-android` (vcpkg's own: static libraries, `c++_shared`, API 28 like the app's minSdk), built with the patched NDK r29, which vcpkg finds through `ANDROID_NDK_HOME` (the preset's `environment`; without it vcpkg's `android.cmake` looks in Windows paths and stops). Host triplet `arm64-termux` from `~/vcpkg-triplets` (for host-only ports such as `vcpkg-cmake`). `VCPKG_FORCE_SYSTEM_BINARIES=1` keeps vcpkg on Termux's cmake and ninja. Ninja reruns CMake, and so vcpkg, when `vcpkg.json` or `vcpkg-configuration.json` changes. A library is only built until `CMakeLists.txt` links it: `fmt::fmt` is (not used in the code yet); `reflectcpp` is built but not linked. Not vcpkg in the Fedora container: its `arm64-linux` libraries are glibc and useless in an APK. The first configure built `fmt`, `reflectcpp`, `yyjson` and `ctre` in 289 s; later ones restore them from vcpkg's binary cache (`~/.cache/vcpkg/archives` in Termux's home).
- The APK is about 90 MB, mostly FFmpeg's libraries from the Qt Multimedia archive.
- **OpenSSL:** FFmpeg's https (and Qt's TLS) loads OpenSSL 3 at run time, and Qt for Android doesn't ship it, so every https URL, Qt's own sample video included, failed with `Couldn't load ssl library` and then `Could not open media. FFmpeg error description: I/O error`. `CMakeLists.txt` bundles KDAB's prebuilt `libssl_3.so` and `libcrypto_3.so` (`add_android_openssl_libraries`) from a sparse clone of `github.com/KDAB/android_openssl` in Termux's `~/android_openssl` (commit `b71f147`, only `ssl_3/arm64-v8a`, `ssl_3/include` and `android_openssl.cmake`), passed in as `ANDROID_OPENSSL_ROOT` by the preset. Termux's own OpenSSL (`pkg`) won't do: its libraries are named `libssl.so.3`, which an APK can't load, and they look for Termux's paths; Fedora's (`dnf`) is glibc. Fixed 2026-10-15: Qt's sample video streamed again.
- Logs: `./buildApk.py --log` after a build, or `adb -s "$(native --adb)" logcat -s Qt qt.multimedia`, or `rish -c 'logcat -s Qt qt.multimedia'` (needs Shizuku).

## Architecture

**Rule (the user's): QML is for UI and I/O only.** Anything that decides something (the playlist and what plays next, saving and restoring, positions, orientation, thumbnails) lives in C++, exposed to QML as models, properties, invokables and signals. QML shows things, binds them, and passes the user's taps on.

- **Start:** `main.cpp` builds the file dialog's name filters from `QMediaFormat` and passes them, with the URL given on the command line, as the required properties `source`, `nameFilters` and `selectedNameFilter` of `MediaPlayer/Main.qml` (`loadFromModule("MediaPlayer", "Main")`). It then calls `session.open(url)`, or `session.resume()` without one.
- **`Main.qml` is the hub:** it owns the only `MediaPlayer`, the `VideoOutput` (with `VideoGestures` inside), the playback bar and the overlays, plus the C++ objects below (`PlaylistModel`, `PlayerSession`, `MediaInfo`), and wires them together. Its handlers only forward taps (`session.next()`, `session.play(index)`, …).
- **`PlaylistModel`** (`src/playlistmodel.{h,cpp}`, a `QAbstractListModel`): the entries (local `content://` files and links) with the roles `source`, `name`, `isMovie`, `thumbnail` and `duration`; `currentIndex`; `shuffle` and `loop` (bound to the playback bar's buttons); `append`, `insertAfterCurrent`, `remove`, `move`; and what plays next or before (`nextIndex`/`previousIndex`: a random other entry with shuffle, wrapping with loop). It saves itself (QSettings group `session`: `playlist` as `[{source, duration}]`, `current`) at every change, and comes back with them.
- **`PlayerSession`** (`src/playersession.{h,cpp}`): plays the playlist on the `MediaPlayer` it's given. `play`, `next`, `previous`, `open` (insert after the current entry and play), `add` (append; plays the first when stopped), `addFolder` (a folder's videos and audio files, in natural name order, then `add`; listed on a worker thread. A `content://` tree from the folder picker is read in one `ContentResolver` query of its children (`DocumentsContract`: id, display name, MIME type), since `QDirListing` through Qt's Android content engine queries the provider again for every file: over 17 s for 100 videos, with nothing on screen, so adding Movies looked broken (seen 2026-10-15; the one-query listing is not yet checked on the phone). Local folders still go through `QDirListing`) and `resume` (the current entry, paused). It advances at end of media (unless the player loops one file) and when the current entry is removed. It keeps each entry's position (QSettings `session/positions`, by source; under 3 s or within 5 s of the end counts as the start), saved every 3 s while playing, on pause and when the app leaves the screen. Loading seeks there once the media is loaded and seekable, then plays or stays paused. Not before `LoadedMedia`: Qt 6.12's FFmpeg backend emits `seekableChanged(true)` while still in `LoadingMedia` (`QFFmpegMediaPlayer::setMediaAsync`) and drops seeks until loaded, so reopening the app started every video from 0 and the pause that followed erased its saved position (fixed 2026-10-15, not yet checked on the phone). Switching entries never hit it, since `seekable` stays true from one file to the next; the first play after that emits `resumedPlaying()`, which shows the `<<` button (back to the start) for 4 s. It finds the video's shape from the metadata (`Resolution`, swapped for a 90°/270° `Orientation` tag), else from the first frame, and emits `wideVideoOpened()` once for a wide video opened to play: `Main.qml` goes full screen. With `fullScreen` set it asks Android for `SENSOR_LANDSCAPE` for a wide video, else `PORTRAIT` (`Activity.setRequestedOrientation` through `QJniObject` on the Android main thread); between videos in full screen it keeps the phone as it is. While a video plays it sets the window's `FLAG_KEEP_SCREEN_ON` (Qt doesn't), so the screen no longer sleeps mid-video; paused, stopped or audio only, it clears it.
- **`Thumbnailer`** (`src/thumbnailer.{h,cpp}`, owned by the model): one entry at a time on a worker thread, Android's `MediaMetadataRetriever` (through `QJniObject`) reads the duration and writes a 320×180 JPEG of the frame a tenth of the way in (10 s at most), or an audio file's cover art, to `<cache>/thumbnails/<sha1 of the source>.jpg`. It reads `content://` URIs and https links; plain http links get nothing, since the app's cleartext policy blocks the retriever's download (FFmpeg still plays them).
- **`MediaInfo`** (`src/mediainfo.{h,cpp}`, in `Main.qml`): what plays and how, for the settings panel's "Info" tab, as `sections` (`[{title, rows: [{label, value}]}]`, already worded, with units): the file (name, format, duration, size or link host), its tags, the video (codec, resolution, rotation, frame rate, bit rate, HDR, decoder, frame format), the audio, and the rendering (the graphics API; not the GPU's name, since `QRhi` needs `Qt6::GuiPrivate`). The decoder comes from the first frame: `Format_SamplerExternalOES` or a texture handle means MediaCodec, named after the first non-software, non-secure decoder `MediaCodecList` lists for the codec's MIME type (as FFmpeg picks it); plain YUV in memory means FFmpeg in software. Audio is always FFmpeg. `MetadataInfo.qml` only shows the sections; the panel calls `refresh()` when it opens, since the renderer only exists once the window has drawn.
- **Playlist panel** (`PlaylistInfo.qml`): translucent, it slides up from the bottom in portrait and in from the right in landscape (`open`, animated). Rows: a `≡` handle that drags the entry elsewhere (`move`), the thumbnail with the duration (green bars on the current entry), the name, `✕`. The header has back, the count, the loop mode (a tap cycles it through the playback bar), add folder (`FolderDialog`) and add files.
- **Hidden controls:** `seeker.opacity` is the "controls shown" flag everywhere. A 3 s `Timer` hides them, windowed through `seeker.hideSeeker`/`showSeeker`, in full screen through `Main.qml`'s `hideControls`/`showControls`. `pokeControls()` shows them and restarts the timer.
- **Theme:** the `Config` singleton has `activeTheme` (dark by default: `#121212`, black and dark grey since 2026-10-15, was the demo's navy `#09102B`), the colors and `isMobileTarget`. Icons come in pairs, `X.svg` and `X_Dark.svg`, chosen by `Config.iconName()`.
- **Adding QML or icons:** list the file in its module's `CMakeLists.txt` (`QML_FILES` / `RESOURCES`). CMake generates each module's `qmldir` in `build/`. The `qmldir` files in the source tree came with the demo, the build doesn't read them, and they are stale (`MediaPlayer/qmldir` lacks `VideoGestures`).

## Claude Code in the repo

- **GitHub Copilot CLI:** from the repository root, run `copilot` to start an
  interactive session after the CLI is installed and authenticated in the
  agent environment. Use `/help` for commands, `/init` to refresh repository
  instructions, `/review` for the current changes, and `/autopilot <objective>`
  for autonomous work.
- **Use Copilot as an advisor:** start `copilot`, switch to Plan mode with
  `Shift+Tab`, then state the decision, relevant files, and requested output.
  For example: `Act only as an advisor. Do not edit files. Review
  @src/playersession.cpp and @MediaPlayer/Main.qml; identify lifecycle risks
  in this proposed playback change and recommend the smallest design.` Include
  "do not edit files" in the prompt when asking for an architectural or code
  critique, and do not approve modification commands. Use `/ask` for a
  side-question or `/rubber-duck` for an independent critique of a
  non-trivial proposal.
- `.claude/settings.json` enables, for every session in this repo, the `design` plugin (`anthropic-plugin-directory`; it takes precedence over the copy synced from claude.ai, same version) and `clangd-lsp`. `qmlls-lsp@local` stays at user scope: its marketplace and Termux's `qmlls6` exist only on this phone.
- GitHub Actions, set up by `/install-github-app` (PR #1), both on the `CLAUDE_CODE_OAUTH_TOKEN` secret (the subscription token) and the Claude GitHub App installed on the repo:
  - `claude.yml`: `@claude` in an issue, PR or review runs Claude Code on GitHub's runners. The job's own permissions are read-only; writes go through the app's token.
  - `claude-code-review.yml`: every PR opened or updated gets an automatic review (`code-review` plugin) with inline comments. It spends subscription usage and Actions minutes (2,000 free a month on a private repo).
  - The action only trusts workflow files identical to `main`'s, so a PR that changes them fails its own check until merged.

## Changes from the demo

- **Launcher icon:** the Qt logo (`android/res/drawable-nodpi/qt_logo.png`, from qtdeclarative's Gallery example) over a white backing in its outline, so its transparent letters come out white, with a play badge on its bottom-right corner, on the app's navy (`#09102B`). It is an adaptive icon (`mipmap-anydpi/ic_launcher.xml`, minSdk 28), and the themed (monochrome) layer is a ring around a play triangle. Set through `QT_ANDROID_PACKAGE_SOURCE_DIR` and `QT_ANDROID_APP_ICON`. The Qt logo is The Qt Company's trademark: fine on the user's own phone, but check Qt's trademark guidelines before publishing.
- **Popups on a phone:** the playlist and settings popups have an implicit width of 380, wider than the phone's 360dp, so their left side was cut off; `Main.qml` caps them at the window's width less 10.
- **Settings panel** (`SettingsInfo.qml`): dark and translucent like the playlist panel in either theme (the demo's was opaque, with a grey border and a drop shadow), green underline on the current tab. Its first tab, "Info" (was "Metadata", the raw `QMediaMetaData` keys and values, bit rates without units), shows `MediaInfo`. `CustomRadioButton` and the tracks' headers are white, since they only appear on that panel.
- **Full screen:** the window and the controls' translucent band are black in full screen (navy otherwise).
- **Video gestures** (`MediaPlayer/VideoGestures.qml`), the same as the Image Board Helper's player (its `installVideoGestures` and `installModalSwipe`, same times and distances):
  - holding the video plays it at 2× while the finger stays down; it does nothing when paused;
  - a tap closes an open overlay, brings hidden controls back, or else plays or pauses. It acts once no second tap has followed within 300 ms;
  - a double tap on the left or right third jumps 5 s back or forward; in the centre it toggles full screen;
  - a quick swipe sideways plays the next file (to the left) or the previous one (to the right); a swipe down leaves full screen.

  In full screen, presses on the bottom strip covered by the controls are left to them. The 2× goes through the `playbackRate` binding (`gestures.held`), so the rate picked in the controls comes back on release.
- **Resume, rotation, playlist panel:** see `PlayerSession`, `PlaylistModel`, `Thumbnailer` and the panel above (2026-10-15). The panel follows the user's screenshots of another player.
- **No opening video:** the demo streamed Qt's sample (`Qt_LogoMergeEffect.mp4` from download.qt.io) at every start; now it opens empty unless given a URL.
- **Playlist:** a tap on a file plays it, even with shuffle on, and closes the list. The demo had no tap on its rows, only the trash button.

## Known issues

- **Vulkan:** don't. On 2026-10-14 the UI drew under Vulkan but the video area was solid red. The cause is in Qt Multimedia 6.12's `ffmpeg/android/qffmpeghwaccel_mediacodec.cpp`: hardware-decoded MediaCodec frames reach the scene graph through an Android `SurfaceTexture` attached to an `ExternalOES` GL texture (`attachToGLContext`, `updateTexImage`), which exists only under OpenGL ES; Qt has no Vulkan path (QTBUG-132174). Vulkan would work only with software decoding, which on this phone plays badly (seen 2026-10-15, when one start fell back to software by accident). OpenGL ES with MediaCodec stays.
- **Silent software fallback:** if MediaCodec isn't available when a video opens (seen right after a force-stop and restart), FFmpeg decodes in software without a word and playback stutters. The log then has no `c2.qti…` decoder lines, and the settings panel's "Info" tab should say "Software (FFmpeg)" under Decoder (not yet checked on the phone: compare a normal start with one under `--sw-decode`).
- **Developer options** (`src/main.cpp`): `--rhi=<api>` (`QSG_RHI_BACKEND`), `--sw-decode` (`QT_FFMPEG_DECODING_HW_DEVICE_TYPES` set empty) and `--scratch` (a separate QSettings file, so tests leave the user's playlist alone). A release APK isn't debuggable, so Qt ignores `am start`'s `applicationArguments` and `extraenvvars_*`; pass them as `--es devArgs "--scratch <url>"`, which `main.cpp` reads from the intent through JNI.
- **Tall videos:** with a tall (portrait) video, the playback bar is pushed down and its bottom row is cut off at the screen edge. A wide video fits. Seen on the phone on 2026-10-14 in the demo build, before this project existed.

## Formatting and clangd

The C/C++ rule in `~/CLAUDE.md` applies here.
- **Format:** the C++ is in Google style (`.clang-format`; the reformat is its own commit). Format with `clang-format -i src/*.cpp src/*.h`.
- **clangd:** the preset exports `build/compile_commands.json`, which clangd finds by itself. It exists only after a native configure and build, which also generate the AUTOMOC and `qmltyperegistrations` sources.
- **Check:** `clangd --check=<file> --check-locations=false` must print no diagnostic.
- **qmlls** (the `qmlls-lsp@local` plugin, see `~/CLAUDE.md`): reads the gitignored `.qmlls.ini` at the root. Its `buildDir` lists `build`, `build/Config` and `build/MediaControls` as rootfs paths (`/data/data/…/rootfs/root/QtMediaPlayer/…`), which also work for native Termux's qmlls (Emacs): those two modules set `OUTPUT_DIRECTORY`, so their `qmldir` sits one level down, and with `build` alone their imports fail. Go-to-definition into another module lands on the build's copy (`build/MediaControls/MediaControls/*.qml`); edit the source file of the same name.
