# Class diagram

[Português](class-diagram.md) · **English**

The C++ classes of `src/` (2026-12-14, `main`, version 0.1.7-beta), in Mermaid: GitHub, VS Code and the Doxygen pages (`native maestro B -d`, the "Diagrama de classes" page) draw the blocks below, and `docs/diagram/class-diagram.html` makes them interactive. Inheritance (`<|--`) taken from the headers and the `.cpp` files; use (`-->`) taken from `src/CLAUDE.md` and the code. One block per area, so it fits on the screen. The QML types (`qml/ui/`, `qml/controls/`, `qml/config/`) are left out, except where one of them is the only one that uses a class. `src/reduce/` (the VideoReducer's MIT engine, `vreduce::`) is left out too.

## The roots

The app has had no root of its own since 0.0.11: `AppBase` and `QtObj` (the roots of 0.0.93, requested on 2026-11-28) were removed by the user's decision of 2026-12-01. A class with Qt's object model inherits directly from `QObject` or from another Qt base (`QAbstractListModel`, `QSortFilterProxyModel`, `QQuickImageResponse`, `QImageIOHandler`, `QImageIOPlugin`, `QQuickAsyncImageProvider`…); a plain C++ one has no base and only appears in the blocks below, next to what uses it.

```mermaid
classDiagram
    direction TB
    QObject <|-- Draw
    QObject <|-- Animations
    QObject <|-- Tabs
    QObject <|-- Info
    QObject <|-- BridgeApp
```

The other direct children of `QObject` appear in the areas below, each one next to what it uses.

## What gets drawn: Draw, the windows, the light (Render, StaticValues)

```mermaid
classDiagram
    direction TB
    QObject <|-- Draw
    Draw <|-- DrawWindows
    DrawWindows <|-- DrawModal
    DrawModal <|-- DrawDialog
    DrawDialog <|-- DrawTagWindow
    DrawModal <|-- DrawMenu
    DrawModal <|-- DrawContextMenu
    DrawContextMenu <|-- DrawItemMenu
    DrawContextMenu <|-- DrawVideoMenu
    DrawWindows <|-- DrawPanel
    DrawWindows <|-- DrawScreen
    DrawWindows <|-- DrawBar
    DrawWindows <|-- DrawControls
    Draw <|-- DrawText
    Draw <|-- Lamp
    Lamp <|-- Light
    Light <|-- Sheen
    Lamp <|-- Glow
    Glow <|-- GroundGlow
    Lamp <|-- Shadow
    Shadow <|-- ShadowTile
    Shadow <|-- ShadowToast
    Shadow <|-- ShadowControls
    Shadow <|-- ShadowBar
    Shadow <|-- ShadowRail
    Shadow <|-- Shade

    class Draw {
        <<abstract>>
        +radius() qreal
        +tone() QColor
        +depth() qreal
        +shadowStrength() qreal
        +shadows() QList~ShadowLayer~
        +styleChanged()
    }
    class DrawWindows {
        <<abstract>>
        +glass, blurs, tint
        +sheen() QList~GlassStep~
        +modal() bool
    }
    class DrawModal {
        <<abstract>>
        +modal() bool
        +open bool
    }
    class DrawContextMenu {
        <<abstract>>
        +menuWidth, rowHeight, iconColumn
        +shadowStrength() qreal
    }
    class DrawText {
        <<abstract>>
        the 36 kinds: the block below
    }
    class Lamp {
        <<abstract>>
        +corner() QPointF
        +direction() QPointF
    }
    class Render {
        <<static, constexpr>>
        +cast(depth) Layer
        +contact(depth) Layer
        +shadowLayers(depth) QList~ShadowLayer~
        +shadeStops() QList~GlassStep~
    }
    class StaticValues {
        <<constexpr>>
        depths, shadow model, lamp
    }
    class ShadowLayer {
        <<gadget>>
        offset, blur, spread, color
    }
    class GlassStep {
        <<gadget>>
        position, color
    }
    Draw ..> Render : the sums
    Lamp ..> Render
    Render ..> StaticValues : the numbers
    Render ..> ShadowLayer
    Render ..> GlassStep
    Colors <.. Render : the theme's colors
    class ShadowCast_qml["ShadowCast.qml"]
    ShadowCast_qml ..> Draw : draws shadows
```

## The texts: DrawText and TextValues

Since 0.0.3 (2026-11-29), every QML text is a kind of `DrawText`: each kind picks its style (`styleOf()`) from the `constexpr` table in `TextValues`, which has a dark half (`kDark`) and a light one (`kLight`). The types are QML singletons; `DrawnText.qml` draws them (`DrawnText { look: BodyText }`). The sizes and the use of each one: `docs/design.md`, section "Textos".

```mermaid
classDiagram
    direction LR
    Draw <|-- DrawText
    DrawText <|-- DisplayText
    DrawText <|-- PromptText
    DrawText <|-- TitleText
    DrawText <|-- HeadingText
    DrawText <|-- NameText
    DrawText <|-- StrongNameText
    DrawText <|-- BodyText
    DrawText <|-- HintText
    DrawText <|-- SubheadText
    DrawText <|-- ButtonText
    DrawText <|-- SmallText
    DrawText <|-- SecondaryText
    DrawText <|-- ActionText
    DrawText <|-- DetailText
    DrawText <|-- ChipText
    DrawText <|-- TabText
    DrawText <|-- LabelText
    DrawText <|-- MonoText
    DrawText <|-- CaptionText
    DrawText <|-- FigureText
    DrawText <|-- NewBadgeText
    DrawText <|-- LinkText
    DrawText <|-- MarkedText
    DrawText <|-- BadgeText
    DrawText <|-- PictureText
    DrawText <|-- SmallPictureText
    DrawText <|-- ToastText
    DrawText <|-- ClockText
    DrawText <|-- SmallClockText
    DrawText <|-- TagText
    DrawText <|-- PictureCaptionText
    DrawText <|-- DurationText
    DrawText <|-- CoverCountText
    DrawText <|-- GestureText
    DrawText <|-- CountText
    DrawText <|-- SmallCountText

    class DrawText {
        <<abstract>>
        +styleOf() StyleOf
        +style() TextValues::Style
        +font, color, transparency, opacity
        +strongColor, quietColor, dimColor, errorColor
        +underline, strikeout, marked, linkColor
        +inBold(), inItalic(), inLink()…
    }
    class TextValues {
        <<constexpr>>
        +kDark, kLight : Theme
        +of(light) Theme
        sizes, spacings, highlighter
    }
    class TextStyle {
        <<struct>>
        size, weight, color role, shadow…
    }
    class TextTheme {
        <<struct>>
        one TextStyle per kind
    }
    DrawText ..> TextValues : the style
    TextValues *-- TextTheme
    TextTheme *-- TextStyle
    TextStyle ..> Colors : the palette role
    class DrawnText_qml["DrawnText.qml"]
    DrawnText_qml ..> DrawText : look
```

## The lists and what plays

```mermaid
classDiagram
    direction TB
    QAbstractListModel <|-- MediaList
    MediaList <|-- PlayQueue
    PlayQueue <|-- PlaylistModel
    PlayQueue <|-- SnapshotQueue
    MediaList <|-- HistoryList
    MediaList <|-- OnlineList
    MediaList <|-- DeviceList
    QAbstractListModel <|-- PlaylistLibrary
    QObject <|-- Tabs
    Tabs <|-- MediaLists
    QQmlParserStatus <|-- MediaLists
    Tabs <|-- FileTabs
    Tabs <|-- HomeTabs
    Tabs <|-- SettingsTabs
    QSortFilterProxyModel <|-- PlaylistSearch
    QObject <|-- PlayerSession
    QObject <|-- PositionBook
    QObject <|-- StateFile
    QObject <|-- LinkResolver
    QObject <|-- MediaNotification

    class MediaLists {
        knows every list
        saves what played, the queue, the positions
    }
    class PlayerSession {
        playFrom(), playOutside(), resumeQueue()
        videoAspect, fullScreen
    }
    class StateFile {
        MessagePack (.bin, owl::serial) on its own thread
    }
    PlaylistLibrary "1" o-- "*" PlaylistModel
    MediaLists --> PlaylistLibrary
    MediaLists --> HistoryList
    MediaLists --> OnlineList
    MediaLists --> SnapshotQueue
    MediaLists --> DeviceList
    MediaLists --> PositionBook
    PlayerSession --> PlayQueue : plays
    PlayerSession --> PositionBook
    PlayerSession --> LinkResolver : links (yt-dlp)
    PlayerSession --> MediaNotification
    PlayerSession --> ScrubPlace : where the preview stopped
    PlaylistLibrary ..> StateFile
    HistoryList ..> StateFile
    OnlineList ..> StateFile
    SnapshotQueue ..> StateFile
    PositionBook ..> StateFile
    PlaylistSearch --> MediaList
    PlaylistSearch --> TagScope : the list's tags
    QAbstractListModel <|-- TileLayout
    TileLayout --> PlaylistSearch : the drawers' layout
    TileLayout --> FileBrowser
    QAbstractListModel <|-- FileBrowser
    QAbstractListModel <|-- TileRow
    TileLayout o-- TileRow
```

## The home screen, the thumbnails and the previews

```mermaid
classDiagram
    direction TB
    QObject <|-- HomeFeed
    QAbstractListModel <|-- HomeStream
    QAbstractListModel <|-- MasonryLayout
    QObject <|-- MediaIndex
    HomeFeed --> HomeStream : paged models
    HomeFeed --> MediaIndex : what the folders hold
    MasonryLayout --> HomeStream
    MediaIndex --> MediaDb : media.db
    QObject <|-- ThumbService
    QObject <|-- ThumbLevel
    QQuickAsyncImageProvider <|-- ThumbProvider
    QQuickImageResponse <|-- ThumbResponse
    ThumbProvider --> ThumbService : the image (thumb) URLs
    ThumbProvider ..> ThumbResponse
    ThumbService --> ThumbQueue
    ThumbService --> Thumbnailer
    ThumbService --> ThumbLevel
    class thumbpages {
        <<namespace>>
        the plain and compressed pages
    }
    ThumbService ..> thumbpages
    QObject <|-- ScenePreview
    QObject <|-- SeekPreview
    ScenePreview --> ThumbService : borrowed decoder
    SeekPreview --> ThumbService
    SeekPreview --> FrameGrabber
    ScenePreview --> FrameGrabber
    FrameGrabber ..> SoftFrames : software frames
    QObject <|-- PreviewRub
    QObject <|-- MemoryCare
    QObject <|-- Info
    Info <|-- MediaInfo
    QObject <|-- InfoReader
    class InfoPage {
        <<struct>>
        the info window's sections
    }
    InfoReader ..> InfoPage : pageOf() (infowriter.h), on owl::fileinfo
    class InfoWindow_qml["InfoWindow.qml"]
    InfoWindow_qml ..> InfoReader : the one info window
```

## Downloads, conversions and the servers

```mermaid
classDiagram
    direction TB
    QAbstractListModel <|-- DownloadManager
    QAbstractListModel <|-- ReduceManager
    QObject <|-- BridgeServer
    QObject <|-- ScriptBridge
    QObject <|-- BridgeApp
    class ManagerApp_scriptbridge["ManagerApp (scriptbridge.cpp)"]
    BridgeApp <|-- ManagerApp_scriptbridge
    QObject <|-- DebugBridge
    QObject <|-- OpenWith
    QObject <|-- FileActions
    QObject <|-- BoardLogins
    QObject <|-- TagScan
    TagScan ..> BoardLogins : the rule34 API key
    TagScan ..> MediaDb : the tags of the files that already exist
    class FileReader_reducemanager["FileReader (reducemanager.cpp)"]
    class vreduce_Reader["vreduce::Reader"]
    vreduce_Reader <|-- FileReader_reducemanager
    ReduceManager ..> FileReader_reducemanager : reads the video
    ScriptBridge *-- ManagerApp_scriptbridge : facade over the managers
    BridgeServer --> BridgeApp : QJSEngine (src/ts/bridge.mjs)
    ScriptBridge --> DownloadManager : queue(), state()
    ScriptBridge --> ReduceManager : conversionOf()
    DebugBridge --> BridgeServer : /debug/* routes
    OpenWith --> DownloadManager : Image Board Helper intents
    class linkprompt {
        <<namespace>>
        watch or download a link
    }
    OpenWith ..> linkprompt
    DownloadManager ..> ReduceManager : reduceIfHeavy()
    ReduceManager ..> ThumbService : measures the video
```

## The search and the tags

```mermaid
classDiagram
    direction TB
    class MediaDb {
        media.db (SQLite), one mutex
        instance()
    }
    class TagCache {
        tags.bin, rebuilt from MediaDb::allTags()
    }
    QObject <|-- SearchService
    QObject <|-- TagSuggestions
    QObject <|-- TagScope
    QObject <|-- SavedSearches
    QAbstractListModel <|-- TagBrowser
    SearchService ..> MediaDb : candidates(), on its own thread
    TagSuggestions ..> MediaDb
    TagScope ..> MediaDb
    TagCache --> MediaDb
    TagBrowser ..> TagCache : the cache first
    TagBrowser ..> MediaDb
    TagBrowser ..> StateFile : tagwindow
    SavedSearches ..> StateFile
    HomeFeed --> SearchService : the home screen's search
    MediaIndex --> MediaDb
```

## Preferences, screen and platform

```mermaid
classDiagram
    direction TB
    QObject <|-- Preferences
    QObject <|-- Colors
    QObject <|-- VideoAspect
    QObject <|-- BackStack
    QObject <|-- AppAccess
    QObject <|-- FrameHint
    QObject <|-- ScreenRate
    QObject <|-- Haptics
    QObject <|-- Keyboard
    QObject <|-- Clipboard
    QObject <|-- SystemGestures
    QObject <|-- HitTest
    QObject <|-- LinkKinds
    QObject <|-- TimeText
    class ViewTops
    class Preferences {
        <<singleton>>
        immersive, fullScreenFill, glass…
        language: system (the default), en, pt_BR
        windowFullScreen(player) bool
    }
    class VideoAspect {
        mode: Auto, Fit, Fill, 21:9, 16:9, 4:3
        box, crops
        choices() QList~AspectChoice~
    }
    class TimeText {
        <<singleton>>
        clock(ms), longClock(ms)
    }
    class applocale {
        <<namespace>>
        the phone's language
    }
    class appversion {
        <<namespace>>
        the build's VERSION (main.cpp, MediaInfo)
    }
    VideoAspect ..> framepacing : cropsToFill
    VideoAspect ..> Preferences : FullScreenFill
    Colors ..> Preferences : theme
    AppTranslator ..> Preferences : language
    AppTranslator ..> applocale : the system default
    class FullScreen_kt["FullScreen.kt (Android)"]
    class QtCameraRoom_kt["QtCameraRoom.kt (Qt package)"]
    FullScreen_kt ..> QtCameraRoom_kt : turns off the camera reservation
    Preferences ..> FullScreen_kt : immersive.cpp (JNI)
    class logfile {
        <<namespace>>
        install(folder, keep) bool
        path() QString
        flush()
        format(record) QString
        write(record)
    }
    class std_thread["std::thread"]
    logfile ..> std_thread : writes on its own thread
    class AppLog {
        <<singleton>>
        logger(), ring()
        setLevelName(name) bool
    }
    AppLog ..> logfile : the file sink (write)
    Preferences ..> AppLog : logLevel (main.cpp)
```

## Animations and image formats

```mermaid
classDiagram
    direction LR
    QObject <|-- Animations
    Animations <|-- FadeAnim
    Animations <|-- SlideAnim
    SlideAnim <|-- BarAnim
    BarAnim <|-- RailAnim
    SlideAnim <|-- WindowSlideAnim
    Animations <|-- NoticeAnim
    NoticeAnim <|-- ToastAnim
    NoticeAnim <|-- ErrorNoticeAnim
    NoticeAnim <|-- RestartOfferAnim
    NoticeAnim <|-- ReturnOfferAnim
    Animations <|-- PaceAnim
    PaceAnim <|-- ScrubPaceAnim
    PaceAnim <|-- SearchPaceAnim
    PaceAnim <|-- ThumbCheckPaceAnim
    Animations <|-- ControlsAnim
    Animations <|-- GestureAnim
    Animations <|-- IconAnim
    Animations <|-- RubAnim
    Animations <|-- ScrollAnim
    Animations <|-- SpinAnim
    Animations <|-- TabAnim
    QImageIOPlugin <|-- AvifPlugin
    QImageIOPlugin <|-- JxlPlugin
    QImageIOPlugin <|-- RawPlugin
    QImageIOPlugin <|-- HeifPlugin
    QImageIOHandler <|-- AvifHandler
    QImageIOHandler <|-- JxlHandler
    QImageIOHandler <|-- RawHandler
    QImageIOHandler <|-- HeifHandler
    AvifPlugin ..> AvifHandler
    JxlPlugin ..> JxlHandler
    RawPlugin ..> RawHandler
    HeifPlugin ..> HeifHandler
```

With a base other than `QObject` directly, or with no base: the subclasses of `QAbstractListModel` (`MediaList` and the lists, `PlaylistLibrary`, `TileLayout`, `TileRow`, `FileBrowser`, `HomeStream`, `MasonryLayout`, `TagBrowser`, `DownloadManager`, `ReduceManager`), `PlaylistSearch` (`QSortFilterProxyModel`), `ThumbProvider` and `ThumbResponse`, the image handlers and plugins (`QImageIOHandler`/`QImageIOPlugin`), the `FileReader` in `reducemanager.cpp` (`vreduce::Reader`), the plain C++ classes (`AppLog`, `AppTranslator`, `MediaDb`, `TagCache`, `Render`, `TextValues`, `ViewTops`…) and the `struct` types. Namespaces of free functions, with no class: `applocale`, `appversion`, `folderpicker`, `linkprompt`, `logfile`, `thumbpages`.
