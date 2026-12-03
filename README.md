# OwlView

[Português](README.pt-BR.md) · **English**

A video, music and image player for Android, built with **Qt Quick** (Qt 6.12) and **Qt Multimedia** on top of FFmpeg and MediaCodec hardware decoding. It started as the [Qt media player demo](https://doc.qt.io/qt-6/qtdoc-demos-mediaplayer-example.html) (qtdoc v6.12.0) and grew into a full app: a home screen with the device's media, playlists, history, link downloads, conversion of heavy videos to 1080p, and a local server for the [Image Board Helper](docs/wiki/Image-Board-Helper.md) userscript.

OwlView · `com.rocha.owlview` · Android 16+ (minSdk 36) · arm64-v8a · Material dark theme · UI in English and Brazilian Portuguese.

## Features

- **Home screen** with the storage's media (For you, Folders, Playlists), as Masonry, double row, single column or list; sorted by name, date, size, type or shuffled; search across all media. A side rail jumps to the sections and hides itself.
- **Playlists**: several, in tabs, with **History** (what played), **Online** (links seen) and **Device**. Drag to reorder, rename, delete, import and export M3U.
- **Hold preview** on a thumbnail: the video plays right in it, and sliding a finger scrubs it end to end; the video opened next starts there, with a button to go back.
- **Playback** that remembers where each file stopped, reopens the queue paused, rotates the screen to the video's shape, has pinch zoom and video gestures (double tap the sides to skip, hold for 2×, drag sideways to seek, swipe to change file) and a scene preview while dragging the seek bar.
- **Images** (including AVIF, JPEG XL, HEIF and RAW) shown in place of the video; long images (webtoon strips) fit the screen width and scroll down.
- **Links**: open a URL, receive links from other apps and download videos with yt-dlp (youtubedl-android) in the background.
- **1080p conversion**: videos beyond what the hardware decoder plays smoothly are converted to H.264 1080p through MediaCodec, asking first or automatically.
- **Image Board Helper**: `intent://` links and an HTTP server at `127.0.0.1:8745` (token, optional, off by default) so the userscript can send booru videos straight to the app.
- **Look**: everything is layered, with content full screen and bars, headers and the rail floating above it in glass and shadow; fixed or floating control bar; no pure black.
- **Back** that follows the path taken: reopens the previous drawer or panel and only leaves the app from the home screen.

## Building

The build runs **on the phone itself**, in native Termux (Termux's Qt 6.12, NDK r30, vcpkg), on a Fedora PC, or in the cloud (GitHub Actions). The usual path:

```sh
./buildApk.py              # build, sign, install with adb and open
./buildApk.py -C           # and run the checks (pyright, qmllint, clangd, clang-tidy)
./buildApk.py -g           # GitHub Actions builds; the phone only signs and installs
./buildApk.py -t           # Linux build for Termux:X11 (build-termux/), opened by ./run-termux.sh
./buildApk.py --usage      # every option, with examples
```

Details (presets, vcpkg, own FFmpeg, keys, unity blocks, PC and Android Studio): [wiki: Compilando](docs/wiki/Compilando.md) (in Portuguese).

## Codespaces

This repository includes `.devcontainer/devcontainer.json` to open a Codespace with basic development tools.

- Editor settings use workspace-relative paths (`${workspaceFolder}`).
- Tools are installed by `.devcontainer/install-tools.sh` through `postCreateCommand`.

After creating the Codespace, wait for `postCreateCommand` to finish so the packages and extensions are ready.

## Tests

One Qt Test executable per `tests/tst_<name>.cpp`, including **screen** tests that load the real QML and tap, hold and drag like the user. They run in the cloud on every push that touches `src/` or `tests/` (the `Tests` workflow). The TypeScript protocol has its own tests in `src/ts` (`npm test`). See [wiki: Testes](docs/wiki/Testes.md) (in Portuguese).

## Layout

| Folder | What it holds |
| --- | --- |
| `src/` | The C++: playback session, lists, thumbnails, downloads, conversions, servers |
| `src/ts/` | The Image Board Helper server's and the debug bridge's protocol, in TypeScript |
| `MediaPlayer/`, `MediaControls/`, `Config/` | The QML modules: window and screens, playback bar, theme |
| `android/` | Manifest, Gradle and the Java/Kotlin side (activity, foreground services) |
| `ports/`, `triplets/` | vcpkg overlays (the own FFmpeg with mbedTLS) |
| `buildapk/` | The build script (`buildApk.py` is only the launcher) |
| `tests/` | The Qt Test tests |
| `docs/` | Wiki, specs, plans and design handoffs |

The architecture on one page: [wiki: Arquitetura](docs/wiki/Arquitetura.md) (in Portuguese). Index of every file: [`docs/file-index.md`](docs/file-index.md).

## License

BSD-3-Clause (the Qt demo's code and this project's), with these exceptions:

- `src/reduce/` (the VideoReducer engine) is MIT.
- The FFmpeg built by the project is LGPL-2.1-or-later.
- LibRaw is statically linked under `LGPL-2.1-only OR CDDL-1.0`: whoever distributes the APK must ship its sources and objects along, or follow the CDDL.
- The launcher icon uses the Qt logo, a registered trademark: check Qt's usage guidelines before publishing.

The license texts are in [`LICENSES/`](LICENSES).
