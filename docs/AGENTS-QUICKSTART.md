# Agent quickstart

One-page summary so an agent can orient fast. Sources of truth, in order:
`CLAUDE.md` (rules, commands) → nested `src/`, `tests/`, `buildapk/`,
`ports/CLAUDE.md` → `done.md` (history) → `TODO.md` (pending, Portuguese).
`docs/file-index.md` lists every tracked file by folder.

## What this is

Android media player in Qt Quick (Qt 6.12, Qt Multimedia with FFmpeg backend),
app OwlView, `com.rocha.owlview` (since 0.0.1; the classes stay in
`com.example.qtmediaplayer`, the old app's id), repo `JoaoRoch4/OwlView`
(`qtmobilemedia` until 2026-11-29). minSdk 36,
NDK r30, OpenGL ES only (never Vulkan). Dark Material theme (`#121212`, no pure
black, highlight `#9E9E9E`). UI strings in English, translated to pt_BR in
`i18n/qtmediaplayer_pt_BR.ts`.

## How it works (one screen)

```
Main.qml (hub, the only MediaPlayer + VideoOutput, bar, drawers, home)
  ├─ PlaylistLibrary → PlaylistModel      several playlists / one playlist
  ├─ HistoryList, OnlineList, SnapshotQueue   other lists (MediaList / PlayQueue)
  ├─ MediaLists                           ties the lists together
  ├─ PlayerSession ← PlayQueue            plays a queue; resume via PositionBook,
  │                                       links via LinkResolver (yt-dlp), orientation
  ├─ StateFile                            all saved JSON, written off the GUI thread
  ├─ ThumbService                         WebP thumbnails, image://thumb/<base64url>
  ├─ TileLayout / HomeFeed / HomeStream / MasonryLayout   list layouts as row models
  ├─ MediaIndex / FileBrowser             storage walking, folder listing (threads)
  ├─ DownloadManager (yt-dlp) / ReduceManager (+ src/reduce)  downloads, 1080p conversion
  ├─ ScriptBridge + BridgeServer (+ src/ts)  HTTP 127.0.0.1:8745 for the userscript
  └─ DebugBridge                          /debug/* routes, debug build only
Kotlin (android/src/com/example/qtmediaplayer): PlayerActivity, Playback/Download/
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
  packages are the `OWL_*` macros of `src/core/addresses.h`; CMake reads it
  (`cmake/addresses.cmake`) and Gradle hands it to the Kotlin
  (`BuildConfig.OWL_*`) and the manifest (`${OWL_*}`).
- Every class has a root (since 0.0.93): a class with Qt's object model
  inherits `QtObj` (`src/core/qtobj.h`, a `QObject` and an `AppBase`), plain C++
  inherits `AppBase` (`src/core/appbase.h`, empty). Not for classes with another
  Qt base (`QAbstractListModel`, `QImageIOHandler`…), structs or `src/reduce/`.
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
- Release key only for signing; never uninstall the app on a signature mismatch.
- After changing `buildApk.py` or `buildapk/`: `python3 buildapk/build_elf.py`.
- New or changed text: regenerate and translate `i18n/qtmediaplayer_pt_BR.ts`.

## Commands

```sh
./buildApk.py                 # build, sign, install, open (--usage lists all options)
./buildApk.py -C              # build + checks (pyright, qmllint, clangd, clang-tidy)
native sh -c 'cmake --preset android && cmake --build --preset android -j 3'
clangd --check=src/<folder>/<file>.cpp --check-locations=false  # must print no diagnostic
python3 -m unittest discover -s buildapk/tests -t .        # buildapk tests
# tests/: cmake --preset termux && cmake --build --preset termux && ctest --preset termux
```

On the Fedora PC use the `pc-*` presets (skill `pc-build`).

## Where to look

| Need | Look at |
| --- | --- |
| Playback, resume, orientation | `src/media/playback/playersession.*`, `src/library/positionbook.*` |
| Playlists and other lists | `src/library/playlistlibrary.*`, `src/library/playlistmodel.*`, `src/library/medialists.*` |
| Saved state | `src/core/statefile.*` |
| Thumbnails | `src/media/thumbs/thumbservice.*`, `src/media/thumbs/thumbqueue.*` |
| Home screen | `src/library/homefeed.*`, `src/library/homestream.*`, `MediaPlayer/Home*.qml` |
| Downloads / conversion | `src/jobs/downloadmanager.*`, `src/jobs/reducemanager.*`, `src/reduce/` |
| Userscript server | `src/connection/bridge/bridgeserver.*`, `src/connection/bridge/scriptbridge.*`, `src/ts/bridge.mts`, `docs/image-board-helper.md` |
| Debug bridge | `src/connection/bridge/debugbridge.*`, `src/ts/debug.mts` |
| Class tree (roots, `Draw`, `DrawText`, lists…) | `docs/class-diagram.md` (also the Doxygen front page, `./buildApk.py --doc`) |
| Look of windows and texts | `src/presentation/style/draw*.h`, `src/presentation/style/textvalues.h`, `docs/design.md` |
| Theme | `Config/Config.qml` |
| Build script | `buildapk/` (`buildApk.py` is a launcher) |
| CI | `.github/workflows/` |
| Design history | `docs/superpowers/specs/`, `docs/superpowers/plans/`, `docs/handoff/` |

## Project tooling

- Skills (`.claude/skills/`): `brainstorming` (before any new feature),
  `cloud-builds` (anything about the Actions runs), `cloud-tests` (a red or
  new test in the cloud), `build-optimization` (a slow build or a cache miss),
  `pc-build` (build/sign/install from the PC).
- Plugins (`.claude/settings.json`): design, frontend-design, superpowers,
  feature-dev, code-modernization, clangd-lsp, qt-development-skills.
- MCP (`.mcp.json`): `owlview-build` (`buildmcp/`: local build, ccache, cloud
  runs, dispatch, push), `owlview-docs` (`docmcp/`: `doc_search`/`doc_symbol`
  before `grep`), Sequential Thinking, Playwright, clion.
- Separate C++ projects, outside the app build: `buildInteractive/`
  (`buildApk.py` in C++ with an FTXUI menu), `codeindex/` (in progress: a
  Clang-built SQLite index of `src/`).
