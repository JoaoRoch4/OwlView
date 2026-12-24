# OwlView

[Português](README.pt-BR.md) · **English**

A video, music and image player for Android, built with **Qt Quick** (Qt 6.12) and **Qt Multimedia** on top of FFmpeg and MediaCodec hardware decoding. It started as the [Qt media player demo](https://doc.qt.io/qt-6/qtdoc-demos-mediaplayer-example.html) (qtdoc v6.12.0) and grew into a full app: a home screen with the device's media, playlists, history, search by tags, link downloads, conversion of heavy videos to 1080p, and a local server for the [Image Board Helper](docs/wiki/Image-Board-Helper-en.md) userscript.

OwlView · `com.rocha.owlview` · version in [`VERSION`](VERSION) · Android 16+ (minSdk 36) · arm64-v8a · Material dark theme · UI in English and Brazilian Portuguese.

## Features

- **Home screen** with the storage's media (For you, Folders, Playlists), as Masonry, double row, single column or list; sorted by name, date, size, type or shuffled; search across all media. A side rail jumps to the sections and hides itself.
- **Search and tags**: the media's titles and tags live in a SQLite database (FTS5), searched off the GUI thread; a tags window lists every tag with its count and adds it to or excludes it from the search; searches can be saved. The tags of files already on the phone can be looked up afterwards (rule34's API).
- **Playlists**: several, in tabs, with **History** (what played), **Online** (links seen) and **Device**. Drag to reorder, rename, delete, import and export M3U.
- **Hold preview** on a thumbnail: the video plays right in it, and sliding a finger scrubs it end to end; the video opened next starts there, with a button to go back.
- **Playback** that remembers where each file stopped, reopens the queue paused, rotates the screen to the video's shape, has pinch zoom and video gestures (double tap the sides to skip, hold for 2×, drag sideways to seek, swipe to change file) and a scene preview while dragging the seek bar.
- **Images** (including AVIF, JPEG XL, HEIF and RAW) shown in place of the video; long images (webtoon strips) fit the screen width and scroll down.
- **Info window**: what a file holds (format, streams, metadata, tags), read off the GUI thread; a tap on a row copies it.
- **Links**: open a URL, receive links from other apps and download in the background, videos with yt-dlp (youtubedl-android) and image board posts with gallery-dl.
- **1080p conversion**: videos beyond what the hardware decoder plays smoothly are converted to H.264 1080p through MediaCodec, asking first or automatically.
- **Image Board Helper**: `intent://` links and an HTTP server on the phone alone, at an address the app draws (optional, off by default) so the userscript can send booru posts, with their tags, straight to the app.
- **Look**: everything is layered, with content full screen and bars, headers and the rail floating above it in glass and shadow; fixed or floating control bar; no pure black.
- **Back** that follows the path taken: reopens the previous drawer or panel and only leaves the app from the home screen.

## Building

The build runs **on the phone itself**, in native Termux (Termux's Qt 6.12.1, NDK r30, vcpkg, LLVM 23), on a Fedora PC, or in the cloud (GitHub Actions). It is driven by **maestro** ([JoaoRoch4/maestro-build](https://github.com/JoaoRoch4/maestro-build)), a separate tool that kept the letters of the old `buildApk.py` (removed from this repository on 2026-12-05):

```sh
maestro B                  # build, sign, install with adb and open
maestro B -C               # and run the checks; a finding stops before installing
maestro B -g               # GitHub Actions builds; the phone only signs and installs
maestro B -A               # the app, .debug and .reldebug side by side, none opened
maestro B -t               # Linux build for Termux:X11 (build/build-termux/), opened by ./run-termux.sh
maestro help               # every option; maestro usage: commands and examples
```

From the Fedora container in Termux, prefix it with `native` (`native maestro B`). Every build folder lives under `build/` (`build/build-no-op` for the everyday `android` preset). The app's own libraries come from vcpkg ([`vcpkg.json`](vcpkg.json)). **owl**, the author's C++ library ([JoaoRoch4/owl-stl](https://github.com/JoaoRoch4/owl-stl)), is compiled from its source into `.a` files (`cmake/owl.cmake`).

Details (presets, vcpkg, own FFmpeg, keys, unity blocks, PC and Android Studio): [wiki: Building](docs/wiki/Compilando-en.md).

## Codespaces

This repository includes `.devcontainer/devcontainer.json` to open a Codespace with basic development tools.

- Editor settings use workspace-relative paths (`${workspaceFolder}`).
- Tools are installed by `.devcontainer/install-tools.sh` through `postCreateCommand`.

After creating the Codespace, wait for `postCreateCommand` to finish so the packages and extensions are ready.

## Tests

`tests/` is a CMake project of its own: one Qt Test executable per `tests/tst_<name>.cpp`, including **screen** tests (`tst_ui_<name>.cpp`) that load the real QML and tap, hold and drag like the user. They run in the cloud on every push that touches `src/`, `tests/`, the QML modules or `cmake/owl.cmake` (the `Tests` workflow); on the phone, from `tests/`: `cmake --preset termux && cmake --build --preset termux && ctest --preset termux`. The TypeScript protocol has its own tests in `src/ts` (`npm test`). See [wiki: Tests](docs/wiki/Testes-en.md).

## Layout

| Folder | What it holds |
| --- | --- |
| `src/` | The C++, by area: `core/` (state files, log, preferences, addresses), `media/` (playback, thumbnails, image formats, file info), `library/` (lists, playlists, home, database, search), `jobs/` (downloads, conversions, tag scan), `connection/` (servers, links, image boards), `storage/`, `presentation/`, `android/`, `reduce/` (the 1080p converter) |
| `src/ts/` | The Image Board Helper server's and the debug bridge's protocol, in TypeScript |
| `qml/ui/`, `qml/controls/`, `qml/config/` | The QML modules: window and screens, playback bar, theme |
| `android/` | Manifest, Gradle and the Kotlin side (activity, foreground services), launcher icons |
| `ports/`, `triplets/` | vcpkg overlays: the own FFmpeg with mbedTLS, libjxl, and owl |
| `cmake/` | Build helpers: unity blocks, clangd database, addresses, formatting, lint |
| `tests/` | The Qt Test tests |
| `codeindex/` | A separate C++ project (in progress): `src/` read by Clang LibTooling into SQLite |
| `web/` | The interface alone, in a browser: the app's QML on Qt for WebAssembly, with invented data ([`web/README.md`](web/README.md), in Portuguese) |
| `buildmcp/`, `docmcp/` | MCP servers for agents: build status and cloud runs, and the code's documentation |
| `tools/` | Setup scripts for a fresh Termux (`tools/termux/`) |
| `docs/` | Wiki, specs, plans and design handoffs |

The architecture on one page: [wiki: Architecture](docs/wiki/Arquitetura-en.md). Index of every file: [`docs/file-index.md`](docs/file-index.md).

## License

BSD-3-Clause (the Qt demo's code and this project's), with these exceptions:

- `src/reduce/` (the VideoReducer engine) is MIT.
- The APK's FFmpeg is built with x264 and x265, so it is GPL-3.0-or-later; Exiv2 (GPL-2.0-or-later) and youtubedl-android (GPL-3.0) are in the APK too: whoever distributes it follows the GPL. Without x264 and x265 (the builds off Android), FFmpeg is LGPL.
- LibRaw is statically linked under `LGPL-2.1-only OR CDDL-1.0`: whoever distributes the APK must ship its sources and objects along, or follow the CDDL.
- The icons are [Phosphor Duotone](https://github.com/phosphor-icons/core), by Phosphor Icons, MIT, but the player bar's, the file types' and the drawer buttons', drawn for the app. Icons from SVG Repo — <https://www.svgrepo.com>. Settings → Credits says the same, with every library in the app, its GitHub page and its license.
- The interface's sounds (`src/presentation/sounds/`) are from [Pixabay](https://pixabay.com/): `advance/` by [juniorsoundays](https://pixabay.com/users/juniorsoundays-19205462/), `back/` by [Arnav Geddada](https://pixabay.com/users/arnav_geddada-51302802/) and `click/` by [DenielCZ](https://pixabay.com/users/denielcz-50993549/), under the [Pixabay Content License](https://pixabay.com/service/license-summary/), which forbids distributing them on their own.

The license texts are in [`LICENSES/`](LICENSES).
