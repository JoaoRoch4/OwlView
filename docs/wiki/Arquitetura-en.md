# Architecture

[Português](Arquitetura.md) · **English**

**The rule:** QML is only interface and input/output. Everything that decides something (what plays next, saving and restoring, positions, orientation, thumbnails, sorting, layout) lives in C++, exposed to QML as models, properties, invokables and signals. The exception is the Image Board Helper server's protocol, written in TypeScript (`src/ts/`) and run in its own `QJSEngine`.

```
Main.qml (the window only) → UiMain.qml (the hub: the single MediaPlayer + VideoOutput, the bar, the drawers, the home screen)
  ├─ PlaylistLibrary → PlaylistModel        many playlists / one playlist
  ├─ HistoryList, OnlineList, SnapshotQueue    the other lists
  ├─ MediaLists                             ties the lists to each other
  ├─ PlayerSession ← PlayQueue              plays a queue; resume through PositionBook,
  │                                         links through LinkResolver (yt-dlp), orientation
  ├─ StateFile                              all saved state (MessagePack), written off the GUI thread
  ├─ ThumbService                           WebP thumbnails, image://thumb/<base64url>
  ├─ TileLayout / HomeFeed / HomeStream / MasonryLayout   list layouts
  ├─ MediaIndex / FileBrowser               storage scan, folder listing
  ├─ DownloadManager / ReduceManager        downloads (yt-dlp), conversion to 1080p
  ├─ ScriptBridge + BridgeServer (+ src/ts) HTTP on a drawn 127.x.y.z:port, threads of its own, for the userscript
  ├─ MediaDb / SearchService / TagBrowser   the SQLite database (FTS5), search and tags
  └─ DebugBridge                            /debug/* routes, only in the debuggable apps
```

## The class tree

The app has had no root of its own since 0.0.11 (the user's decision of 2026-12-01: `AppBase` and `QtObj`, the roots from 0.0.93, were removed). A class with signals, properties or QML inherits directly from `QObject` or another Qt base (`QAbstractListModel`, `QImageIOHandler`…); a plain C++ class has no base.

```
QObject
├─ Draw
│  ├─ DrawWindows   the glass of windows, menus, drawers, bars
│  ├─ DrawText      the 36 text styles (BodyText, ClockText…)
│  └─ Lamp          the light and the shadows
├─ Animations       timings and curves of each movement
└─ Tabs, Info, PlayerSession, Preferences, ThumbService…

Render, StaticValues, TextValues, MediaDb, FrameGrabber…   (plain C++, no base)
```

The full diagram, by area, is in `docs/class-diagram.md` (GitHub renders it), which is also the front page of the Doxygen documentation (`native maestro B -d`).

## QML modules

| Module | Contents |
| --- | --- |
| `qml/ui/` (module `Ui`) | In folders by role (`app`, `home`, `player`, `drawers`, `settings`, `windows`, `widgets`, `look`): the window (`Main.qml`), what goes in it (`UiMain.qml` and its parts: `VideoStage`, `PlayerControls`, `EdgePulls`…), the home screen (`Home*.qml`), the drawers, menus, dialogs, the Settings |
| `qml/controls/` (`MediaControls`) | The playback bar: transport, seek, volume, speed |
| `qml/config/` (`Config`) | The theme: colors, sizes, icons (`Config.iconName()` picks `X.svg` or `X_Dark.svg`) |

The C++ types live in the executable's module, `io.qt.filenameprovider` (the name inherited from the demo). A new QML file or icon goes into its module's `CMakeLists.txt`.

## The lists

Each list has its own code and its own file:

- `PlaylistLibrary` (`playlists.bin`) holds the playlists; each one is a `PlaylistModel` with the entries, the current item, the shuffle order and the repeat mode.
- `HistoryList` (`history.bin`): what played, newest on top.
- `OnlineList` (`online.bin`): the links seen.
- `SnapshotQueue` (`queue.bin`): a frozen copy of the list playback started from.
- `DeviceList`: the device's media, in the Device tab.

They only share the `MediaList` (what the drawer shows) and `PlayQueue` (what the player plays) interfaces. `MediaLists` is the only one that knows them all: it records what played, carries renames and removals to all of them and keeps the queue.

## Playback

`PlayerSession` plays a queue on the `MediaPlayer`: it loads and resumes (seeking only after `LoadedMedia`, because Qt 6.12's FFmpeg backend discards earlier seeks), shows images in place of the video, resolves links through yt-dlp, rotates the screen to match the video's shape, keeps the screen on, asks about heavy videos and feeds the media notification. Positions are kept in `PositionBook` (`positions.bin`).

## The Back button

In Qt 6.12, an Android Back that no item accepts sends the app to the background, and the window's `closing` never arrives. Back arrives through key events, only to the focused item and its parents. So the root of `UiMain` is a `BackScope`, which holds focus and accepts Back while there is somewhere to go back to, and every popup has `focus: true`, so that Qt closes it first.

What Back does is decided by `BackStack` (C++): `UiMain` reports each place it reaches (the home screen in a tab or the player, and a drawer, the settings or the info card on top, with their tab), and Back reopens the previous one. The home screen with nothing open is the root: there Back closes the search, the folder or the rail, and then exits the app.

## Persistence

Every saved list goes through `StateFile`: a dirty flag, a snapshot on the GUI thread and the write on a thread of its own. Since 2026-12-12 the file is `<nome>.bin`, in MessagePack through `owl::serial` (from the `owl` stl, `cmake/owl.cmake`), written all or nothing; the old `<nome>.json` is read once, as long as the `.bin` doesn't exist, and stays where it was. **Never write to disk or `fsync` on the GUI thread**: that caused ANRs. An unreadable file is kept as `<nome>.bad`. `QSettings` holds only the small preferences.

## Thumbnails

`ThumbService` generates WebP at 640, 256 and 128 px in `thumbs/v4/` and keeps the facts (format, duration, fps) in `thumbs/v3/facts.bin`. QML requests them as `image://thumb/<base64url>` through an asynchronous provider; one thread decodes them, the on-screen ones first, top to bottom, and cancels whatever has left the screen.

Holding a thumbnail plays the video in it (`ScenePreview`), and sliding the finger scrubs it: from the point where the slide starts, the right edge is the end of the video and the left edge the start (`PreviewRub`). Where the finger lifts is saved: the thumbnail resumes from there the next time it's held, and the video opened right after starts there, with a button to go back to the saved position (`ScrubPlace`).

## Android side

The Android side lives in `android/src/com/rocha/owlview/` (`com/example/qtmediaplayer` until 2026-12-03), all in Kotlin since OwlView 0.0.1: `PlayerActivity`, the foreground services (`PlaybackService`, `DownloadService`, `ReduceService`, `BridgeService`), `TreePicker`, `HeifDecoder`, `GalleryDl` and `YtDlpLines` (the downloads through gallery-dl and yt-dlp) and small utilities (`AppAccess`, `AppExit`, `AppLocale`, `FullScreen`, `RefreshRate`). C++ reaches it through `QJniObject`, or through `src/android/jnicall.h` when the Java exception matters. The image formats beyond Qt's own (`qavif`, `qjxl`, `qraw`, `qheif`) are static plugins.

## Known issues

- **No Vulkan:** MediaCodec frames only reach the scene graph as a GL `ExternalOES` texture.
- **Qt accessibility turned off:** the bridge froze the main thread and caused ANRs on rotation. Turn it on with `--a11y` in the `devArgs` extra.
- Qt for Android has no ICU: the natural order of names is `naturalCompare()` (`owl/external/qt/core/naturalorder.h`, from owl-stl).
- If MediaCodec isn't available, FFmpeg decodes on the CPU without warning (the Info card shows "Software (FFmpeg)").
