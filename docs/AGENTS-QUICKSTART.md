# Agent quickstart

[Português](AGENTS-QUICKSTART.pt-BR.md) · **English**

One-page summary so an agent can orient fast. Sources of truth, in order:
`CLAUDE.md` (rules, commands) → nested `src/`, `tests/`,
`ports/CLAUDE.md` → `done.md` (history) → `TODO.md` (pending, Portuguese).
`docs/file-index.md` lists every tracked file by folder.

## What this is

Android media player in Qt Quick (Qt 6.12, Qt Multimedia with FFmpeg backend),
app OwlView, `com.rocha.owlview` (since 0.0.1; the classes too since
0.0.11, `com.example.qtmediaplayer` before), repo `JoaoRoch4/OwlView`
(`qtmobilemedia` until 2026-11-29). minSdk 36,
NDK r30, LLVM 23 everywhere (phone and cloud, since 2026-12-05), OpenGL ES
only (never Vulkan). Depends on the stl `owl` (`JoaoRoch4/owl-stl`, compiled
from source into `.a` files by `cmake/owl.cmake`). Dark Material theme (`#121212`, no pure
black, highlight `#9E9E9E`). UI strings in English, translated to pt_BR in
`i18n/qtmediaplayer_pt_BR.ts`.

## How it works (one screen)

```
Main.qml → UiMain.qml (the hub: the only MediaPlayer + VideoOutput, bar, drawers, home)
  ├─ PlaylistLibrary → PlaylistModel      several playlists / one playlist
  ├─ HistoryList, OnlineList, SnapshotQueue   other lists (MediaList / PlayQueue)
  ├─ MediaLists                           ties the lists together
  ├─ PlayerSession ← PlayQueue            plays a queue; resume via PositionBook,
  │                                       links via LinkResolver (yt-dlp), orientation
  ├─ StateFile                            all saved state (MessagePack <name>.bin),
  │                                       written off the GUI thread
  ├─ ThumbService                         WebP thumbnails, image://thumb/<base64url>
  ├─ TileLayout / HomeFeed / HomeStream / MasonryLayout   list layouts as row models
  ├─ MediaIndex / FileBrowser             storage walking, folder listing (threads)
  ├─ DownloadManager (yt-dlp) / ReduceManager (+ src/reduce)  downloads, 1080p conversion
  ├─ ScriptBridge + BridgeServer (+ src/ts)  HTTP on a drawn 127.x.y.z:port, threads of its own, for the userscript
  └─ DebugBridge                          /debug/* routes, debuggable builds only
Kotlin (android/src/com/rocha/owlview): PlayerActivity, Playback/Download/
Reduce/BridgeService, TreePicker, HeifDecoder…; C++ calls it via QJniObject or
jnicall.h (what it calls is @JvmStatic or const val in a companion object).
```

## Hard rules

- QML is UI and I/O only; anything that decides lives in C++ (models,
  properties, invokables, signals). Exception: `src/ts/` protocol.
- QML strongly typed: `Q_GADGET` + `QML_VALUE_TYPE`, every `Q_PROPERTY` `FINAL`,
  no `var`, every function annotated; qmllint must stay at 0 warnings.
- Never write to disk or fsync on the GUI thread (use `StateFile`).
- No address written in the code (since 0.0.9): hosts, ports, URLs, absolute
  paths, resources, the Kotlin package, extras, providers and other apps'
  packages are the `OWL_*` macros of `src/core/addresses.h` and the headers
  beside it, one per subject (its comment lists them); CMake reads them
  (`cmake/addresses.cmake`) and Gradle hands them to the Kotlin
  (`BuildConfig.OWL_*`) and the manifest (`${OWL_*}`).
- All C++ of `src/` is in its folder's namespace, `owl::<category>[::<sub>]`;
  a reference to another category starts with `owl::` (`src/CLAUDE.md`).
- Logging is `owl::core::applog` (`src/core/applog/`), never `qDebug` & co. or
  `Q_LOGGING_CATEGORY` (since 2026-12-14; `cmake/nologmacros.cmake` stops the
  configure).
- A mutex shared between threads is `owl::core::Mutex` with
  `OWL_GUARDED_BY` (`-Werror=thread-safety`; `docs/thread-safety.md`).
- No root of the app's own (since 0.0.11, the user's decision of 2026-12-01;
  0.0.93's `AppBase` and `QtObj` are gone): a class with Qt's object model
  inherits `QObject` (or another Qt base) directly, plain C++ has no base.
  The tree: `docs/class-diagram.md`.
- `src/` in folders by role (`src/CLAUDE.md`); includes stay flat, so header
  names are unique (`cmake/sourcedirs.cmake` stops the configure otherwise).
- C++: Google style, no `reinterpret_cast` (`std::bit_cast`), a `<name>.cpp`
  whose header has `Q_OBJECT` ends with `#include "moc_<name>.cpp"  // IWYU pragma: keep`,
  PCH never holds a project header. Every source is in a unity block, packed
  at configure time by `cmake/unity_blocks.py` (`cmake/unity.cmake`): edit
  files in place, new ones join a block by themselves.
- New QML file or resource: add it to its module's `CMakeLists.txt`.
- New C++ logic comes with a Qt Test (`add_qt_test` in `tests/CMakeLists.txt`);
  UI features also get a screen test (`tests/ui/uiharness`). Tests run in the
  cloud (`gh workflow run tests.yml --ref main`).
- No OpenSSL in the APK (mbedTLS). Only a port's own files go in `ports/<port>/`.
- Release key (`~/.android/release.keystore`, the `joao.jks` since 2026-12-13)
  only for signing; never uninstall the app on a signature mismatch.
- The build is the maestro (`~/projects/maestro-build`, its own `CLAUDE.md`); agents call
  `native maestro` with the whole line, never bare (no stdin: the menu and prompts hang).
  `buildApk.py`/`buildapk/` went to `~/projects/archive/Legacy/` on 2026-12-05.
- New or changed text: regenerate and translate `i18n/qtmediaplayer_pt_BR.ts`.

## Commands

```sh
native maestro B -B           # build, sign, install, open (native maestro help lists all options)
native maestro B -C -B        # build + checks (qmllint, clangd, clang-tidy)
native sh -c 'cmake --preset android && cmake --build --preset android -j 3'
clangd --check=src/<folder>/<file>.cpp --check-locations=false  # must print no diagnostic
# tests/: cmake --preset termux && cmake --build --preset termux && ctest --preset termux
# a cloud session (Claude on the web): tests/quick/, its command at the top of its CMakeLists.txt
```

Build folders live in `build/`: `build/build-no-op` for the everyday preset
(`android`, `pc-android`), `build/build-<name>` for the others
(`build/build-max`, `build/build-termux`…),
`build/build-tests` for `tests/`. On the Fedora PC use the `pc-*` presets
(skill `pc-build`).

## Where to look

| Need | Look at |
| --- | --- |
| Playback, resume, orientation | `src/media/playback/playersession.*`, `src/library/home/positionbook.*` |
| Playlists and other lists | `src/library/playlist/playlistlibrary.*`, `src/library/playlist/playlistmodel.*`, `src/library/medialists.*` |
| Saved state | `src/core/statefile.*`, `src/core/statecodec.h` |
| Thumbnails | `src/media/thumbs/thumbservice.*`, `src/media/thumbs/thumbqueue.*` |
| Home screen | `src/library/home/homefeed.*`, `src/library/home/homestream.*`, `qml/ui/home/Home*.qml` |
| Downloads / conversion | `src/jobs/downloadmanager.*`, `src/jobs/reducemanager.*`, `src/reduce/` |
| Userscript server | `src/connection/bridge/bridgeserver.*`, `src/connection/bridge/scriptbridge.*`, `src/ts/bridge.mts`, `docs/image-board-helper.md` |
| Debug bridge | `src/connection/bridge/debugbridge.*`, `src/ts/debug.mts` |
| The app's log | `src/core/applog/` (categories in `categories.h`) |
| The stl (`owl::serial`, the log, file info…) | `cmake/owl.cmake` (`JoaoRoch4/owl-stl`, its own `CLAUDE.md`) |
| Class tree (roots, `Draw`, `DrawText`, lists…) | `docs/class-diagram.md` (also the Doxygen front page, `native maestro B -d`) |
| Look of windows and texts | `src/presentation/style/draw*.h`, `src/presentation/style/textvalues.h`, `docs/design.md` |
| Theme | `qml/config/Config.qml` |
| Build tool | the maestro, `~/projects/maestro-build` (`JoaoRoch4/maestro-build`) |
| CI | `.github/workflows/` |
| Design history | `docs/superpowers/specs/`, `docs/superpowers/plans/`, `docs/handoff/` |

## Project tooling

- Skills (`.claude/skills/`): `brainstorming` (before any new feature),
  `cloud-builds` (anything about the Actions runs), `cloud-tests` (a red or
  new test in the cloud), `build-optimization` (a slow build or a cache miss), `build-engineering` (a step that reruns with nothing edited),
  `pc-build` (build/sign/install from the PC).
- Plugins (`.claude/settings.json`): design, frontend-design, superpowers,
  feature-dev, code-modernization, clangd-lsp, qt-development-skills.
- MCP (`.mcp.json`): `owlview-build` (`buildmcp/`: a local build's status, ccache, cloud
  runs, dispatch, push), `owlview-docs` (`docmcp/`: `doc_search`/`doc_symbol`
  before `grep`), `maestro` (`maestro mcp`, the Termux-native one) and
  `maestro-standalone` (`../maestro-build/maestromcp/`), Sequential Thinking,
  Playwright, clion.
- Separate C++ project, outside the app build: `codeindex/` (in progress: a
  Clang-built SQLite index of `src/`).
