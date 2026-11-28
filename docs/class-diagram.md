# Diagrama de classes

As classes C++ de `src/` (2026-11-28, branch `feat/fullscreen-aspect`), em Mermaid: o GitHub e o VS Code desenham os blocos abaixo. Herança (`<|--`) tirada dos headers; uso (`-->`) tirado de `src/CLAUDE.md` e do código. Um bloco por área, para caber na tela. Os tipos QML (`MediaPlayer/`, `MediaControls/`, `Config/`) ficam de fora, exceto onde um deles é o único que usa uma classe.

## O que se desenha: Draw, as janelas, a luz (Render, StaticValues)

```mermaid
classDiagram
    direction TB
    QObject <|-- Draw
    Draw <|-- DrawWindows
    DrawWindows <|-- DrawDialog
    DrawWindows <|-- DrawMenu
    DrawWindows <|-- DrawContextMenu
    DrawContextMenu <|-- DrawItemMenu
    DrawContextMenu <|-- DrawVideoMenu
    DrawWindows <|-- DrawPanel
    DrawWindows <|-- DrawScreen
    DrawWindows <|-- DrawBar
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
        +shadows() QList~ShadowLayer~
        +styleChanged()
    }
    class DrawWindows {
        <<abstract>>
        +glass, blurs, tint
        +sheen() QList~GlassStep~
        +modal() bool
    }
    class DrawContextMenu {
        <<abstract>>
        +menuWidth, rowHeight, iconColumn
        +modal() bool
        +shadowStrength() qreal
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
        profundidades, modelo de sombra, lâmpada
    }
    class ShadowLayer {
        <<gadget>>
        offset, blur, spread, color
    }
    class GlassStep {
        <<gadget>>
        position, color
    }
    Draw ..> Render : as somas
    Lamp ..> Render
    Render ..> StaticValues : os números
    Render ..> ShadowLayer
    Render ..> GlassStep
    Colors <.. Render : as cores do tema
    class ShadowCast_qml["ShadowCast.qml"]
    ShadowCast_qml ..> Draw : desenha shadows
```

## As listas e o que toca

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
    Tabs <|-- FileTabs
    Tabs <|-- HomeTabs
    Tabs <|-- SettingsTabs
    QSortFilterProxyModel <|-- PlaylistSearch

    class MediaLists {
        conhece todas as listas
        grava o que tocou, a fila, as posições
    }
    class PlayerSession {
        playFrom(), playOutside(), resumeQueue()
        videoAspect, fullScreen
    }
    class StateFile {
        JSON em thread própria (QSaveFile)
    }
    PlaylistLibrary "1" o-- "*" PlaylistModel
    MediaLists --> PlaylistLibrary
    MediaLists --> HistoryList
    MediaLists --> OnlineList
    MediaLists --> SnapshotQueue
    MediaLists --> PositionBook
    PlayerSession --> PlayQueue : toca
    PlayerSession --> PositionBook
    PlayerSession --> LinkResolver : links (yt-dlp)
    PlayerSession --> MediaNotification
    PlaylistLibrary ..> StateFile
    HistoryList ..> StateFile
    OnlineList ..> StateFile
    SnapshotQueue ..> StateFile
    PositionBook ..> StateFile
    PlaylistSearch --> MediaList
    QAbstractListModel <|-- TileLayout
    TileLayout --> PlaylistSearch : layout das gavetas
    TileLayout --> FileBrowser
    QAbstractListModel <|-- FileBrowser
    QAbstractListModel <|-- TileRow
    TileLayout o-- TileRow
```

## A tela inicial, as miniaturas e as prévias

```mermaid
classDiagram
    direction TB
    QObject <|-- HomeFeed
    QAbstractListModel <|-- HomeStream
    QAbstractListModel <|-- MasonryLayout
    HomeFeed --> HomeStream : models paginados
    HomeFeed --> MediaIndex : o que as pastas têm
    MasonryLayout --> HomeStream
    MediaIndex --> MediaDb : media.db
    QObject <|-- ThumbService
    QQuickAsyncImageProvider <|-- ThumbProvider
    QQuickImageResponse <|-- ThumbResponse
    ThumbProvider --> ThumbService : as URLs image (thumb)
    ThumbProvider ..> ThumbResponse
    ThumbService --> ThumbQueue
    ThumbService --> Thumbnailer
    ThumbService --> ThumbLevel
    QObject <|-- ScenePreview
    QObject <|-- SeekPreview
    ScenePreview --> ThumbService : decodificador emprestado
    SeekPreview --> ThumbService
    SeekPreview --> FrameGrabber
    QObject <|-- MemoryCare
    QObject <|-- Info
    Info <|-- FileInfo
    Info <|-- MediaInfo
```

## Downloads, conversões e os servidores

```mermaid
classDiagram
    direction TB
    QAbstractListModel <|-- DownloadManager
    QAbstractListModel <|-- ReduceManager
    QObject <|-- BridgeServer
    QObject <|-- ScriptBridge
    QObject <|-- BridgeApp
    QObject <|-- DebugBridge
    QObject <|-- OpenWith
    QObject <|-- FileActions
    QObject <|-- BoardLogins
    ScriptBridge *-- BridgeApp : fachada sobre os managers
    BridgeServer --> BridgeApp : QJSEngine (src/ts/bridge.mjs)
    ScriptBridge --> DownloadManager : queue(), state()
    ScriptBridge --> ReduceManager : conversionOf()
    DebugBridge --> BridgeServer : rotas /debug/*
    OpenWith --> DownloadManager : intents do Image Board Helper
    DownloadManager ..> ReduceManager : reduceIfHeavy()
    ReduceManager ..> ThumbService : mede o vídeo
    FileActions --> FileInfo : o painel Info
```

## Preferências, tela e plataforma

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
    QObject <|-- PreviewRub
    QObject <|-- TimeText
    class Preferences {
        <<singleton>>
        immersive, fullScreenFill, glass…
        windowFullScreen(player) bool
    }
    class VideoAspect {
        mode: Auto, Fit, Fill, 21:9, 16:9, 4:3
        box, crops
        choices() QList~AspectChoice~
    }
    class AppTranslator
    VideoAspect ..> framepacing : cropsToFill
    VideoAspect ..> Preferences : FullScreenFill
    Colors ..> Preferences : tema
    AppTranslator ..> Preferences : language
    class FullScreen_kt["FullScreen.kt (Android)"]
    class QtCameraRoom_kt["QtCameraRoom.kt (pacote do Qt)"]
    FullScreen_kt ..> QtCameraRoom_kt : desliga a reserva da câmera
    Preferences ..> FullScreen_kt : immersive.cpp (JNI)
    class logfile {
        <<namespace>>
        install(folder, keep) bool
        path() QString
        flush()
        format(type, context, message) QString
    }
    logfile ..> QThread : grava numa thread própria
```

## Animações e formatos de imagem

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

Sem base Qt (classes simples): `AppTranslator`, `FrameGrabber`, `MediaDb`, `Render`, `ScrubPlace`, `SoftFrames`, `StaticValues`, `ThumbQueue`, `Thumbnailer`, `ViewTops`.
