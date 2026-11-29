# Diagrama de classes

As classes C++ de `src/` (2026-11-29, `main`, versão 0.0.6), em Mermaid: o GitHub, o VS Code e as páginas do Doxygen (`buildApk.py --doc`, a página "Diagrama de classes") desenham os blocos abaixo, e o `docs/diagram/class-diagram.html` os deixa interativos. Herança (`<|--`) tirada dos headers e dos `.cpp`; uso (`-->`) tirado de `src/CLAUDE.md` e do código. Um bloco por área, para caber na tela. Os tipos QML (`MediaPlayer/`, `MediaControls/`, `Config/`) ficam de fora, exceto onde um deles é o único que usa uma classe. O `src/reduce/` (o motor MIT do VideoReducer, `vreduce::`) também fica de fora: ele não segue a regra das raízes.

## As raízes: AppBase e QtObj

Desde a 0.0.93 (pedidos do usuário de 2026-11-28), toda classe do app desce de uma de duas raízes. `AppBase` é C++ puro, vazia, sem função virtual: quem não tem o modelo de objetos do Qt herda dela direto. `QtObj` é um `QObject` e um `AppBase` (o `QObject` primeiro, como o moc exige): toda classe que era `QObject` herda dela. Ficam de fora as classes cuja base do Qt é outro `QObject` (`QAbstractListModel`, `QSortFilterProxyModel`, `QQuickImageResponse`…) ou outra classe do Qt (`QImageIOHandler`, `QImageIOPlugin`, `QQuickAsyncImageProvider`), porque um objeto C++ só tem um `QObject`; as `struct` (os registros JSON do reflect-cpp e os value types: uma base tomaria o primeiro valor do `{…}`); e o `src/reduce/`.

```mermaid
classDiagram
    direction TB
    QObject <|-- QtObj
    AppBase <|-- QtObj
    QtObj <|-- Draw
    QtObj <|-- Animations
    QtObj <|-- Tabs
    QtObj <|-- Info
    QtObj <|-- BridgeApp
    AppBase <|-- AppTranslator
    AppBase <|-- FrameGrabber
    AppBase <|-- MediaDb
    AppBase <|-- Render
    AppBase <|-- ScrubPlace
    AppBase <|-- SoftFrames
    AppBase <|-- StaticValues
    AppBase <|-- TextValues
    AppBase <|-- Thumbnailer
    AppBase <|-- ThumbQueue
    AppBase <|-- ViewTops
    class Writer_logfile["Writer (logfile.cpp)"]
    class Statement_mediadb["Statement (mediadb.cpp)"]
    AppBase <|-- Writer_logfile
    AppBase <|-- Statement_mediadb

    class AppBase {
        <<empty>>
        sem base, sem vtable
    }
    class QtObj {
        <<uncreatable>>
        QObject + AppBase
        using QObject::QObject
    }
```

Os outros filhos diretos de `QtObj` aparecem nas áreas abaixo, cada um ao lado do que usa.

## O que se desenha: Draw, as janelas, a luz (Render, StaticValues)

```mermaid
classDiagram
    direction TB
    QtObj <|-- Draw
    Draw <|-- DrawWindows
    DrawWindows <|-- DrawDialog
    DrawWindows <|-- DrawMenu
    DrawWindows <|-- DrawContextMenu
    DrawContextMenu <|-- DrawItemMenu
    DrawContextMenu <|-- DrawVideoMenu
    DrawWindows <|-- DrawPanel
    DrawWindows <|-- DrawScreen
    DrawWindows <|-- DrawBar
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
    class DrawContextMenu {
        <<abstract>>
        +menuWidth, rowHeight, iconColumn
        +modal() bool
        +shadowStrength() qreal
    }
    class DrawText {
        <<abstract>>
        as 36 espécies: o bloco abaixo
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

## Os textos: DrawText e TextValues

Desde a 0.0.3 (2026-11-29), todo texto do QML é uma espécie de `DrawText`: cada uma escolhe o seu estilo (`styleOf()`) na tabela `constexpr` do `TextValues`, que tem uma metade escura (`kDark`) e uma clara (`kLight`). Os tipos são singletons do QML; o `DrawnText.qml` os desenha (`DrawnText { look: BodyText }`). Os tamanhos e o uso de cada um: `docs/design.md`, seção "Textos".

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
        tamanhos, espaçamentos, marca-texto
    }
    class TextStyle {
        <<struct>>
        size, weight, papel da cor, sombra…
    }
    class TextTheme {
        <<struct>>
        um TextStyle por espécie
    }
    DrawText ..> TextValues : o estilo
    TextValues *-- TextTheme
    TextTheme *-- TextStyle
    TextStyle ..> Colors : o papel da paleta
    class DrawnText_qml["DrawnText.qml"]
    DrawnText_qml ..> DrawText : look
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
    QtObj <|-- Tabs
    Tabs <|-- MediaLists
    QQmlParserStatus <|-- MediaLists
    Tabs <|-- FileTabs
    Tabs <|-- HomeTabs
    Tabs <|-- SettingsTabs
    QSortFilterProxyModel <|-- PlaylistSearch
    QtObj <|-- PlayerSession
    QtObj <|-- PositionBook
    QtObj <|-- StateFile
    QtObj <|-- LinkResolver
    QtObj <|-- MediaNotification
    AppBase <|-- ScrubPlace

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
    PlayerSession --> ScrubPlace : onde a prévia parou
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
    QtObj <|-- HomeFeed
    QAbstractListModel <|-- HomeStream
    QAbstractListModel <|-- MasonryLayout
    QtObj <|-- MediaIndex
    AppBase <|-- MediaDb
    HomeFeed --> HomeStream : models paginados
    HomeFeed --> MediaIndex : o que as pastas têm
    MasonryLayout --> HomeStream
    MediaIndex --> MediaDb : media.db
    QtObj <|-- ThumbService
    QtObj <|-- ThumbLevel
    AppBase <|-- ThumbQueue
    AppBase <|-- Thumbnailer
    QQuickAsyncImageProvider <|-- ThumbProvider
    QQuickImageResponse <|-- ThumbResponse
    ThumbProvider --> ThumbService : as URLs image (thumb)
    ThumbProvider ..> ThumbResponse
    ThumbService --> ThumbQueue
    ThumbService --> Thumbnailer
    ThumbService --> ThumbLevel
    class thumbpages {
        <<namespace>>
        as páginas simples e comprimidas
    }
    ThumbService ..> thumbpages
    QtObj <|-- ScenePreview
    QtObj <|-- SeekPreview
    AppBase <|-- FrameGrabber
    AppBase <|-- SoftFrames
    ScenePreview --> ThumbService : decodificador emprestado
    SeekPreview --> ThumbService
    SeekPreview --> FrameGrabber
    ScenePreview --> FrameGrabber
    FrameGrabber ..> SoftFrames : quadros por software
    QtObj <|-- PreviewRub
    QtObj <|-- MemoryCare
    QtObj <|-- Info
    Info <|-- FileInfo
    Info <|-- MediaInfo
```

## Downloads, conversões e os servidores

```mermaid
classDiagram
    direction TB
    QAbstractListModel <|-- DownloadManager
    QAbstractListModel <|-- ReduceManager
    QtObj <|-- BridgeServer
    QtObj <|-- ScriptBridge
    QtObj <|-- BridgeApp
    class ManagerApp_scriptbridge["ManagerApp (scriptbridge.cpp)"]
    BridgeApp <|-- ManagerApp_scriptbridge
    QtObj <|-- DebugBridge
    QtObj <|-- OpenWith
    QtObj <|-- FileActions
    QtObj <|-- BoardLogins
    class FileReader_reducemanager["FileReader (reducemanager.cpp)"]
    class vreduce_Reader["vreduce::Reader"]
    vreduce_Reader <|-- FileReader_reducemanager
    ReduceManager ..> FileReader_reducemanager : lê o vídeo
    ScriptBridge *-- ManagerApp_scriptbridge : fachada sobre os managers
    BridgeServer --> BridgeApp : QJSEngine (src/ts/bridge.mjs)
    ScriptBridge --> DownloadManager : queue(), state()
    ScriptBridge --> ReduceManager : conversionOf()
    DebugBridge --> BridgeServer : rotas /debug/*
    OpenWith --> DownloadManager : intents do Image Board Helper
    class linkprompt {
        <<namespace>>
        assistir ou baixar um link
    }
    OpenWith ..> linkprompt
    DownloadManager ..> ReduceManager : reduceIfHeavy()
    ReduceManager ..> ThumbService : mede o vídeo
    FileActions --> FileInfo : o painel Info
```

## Preferências, tela e plataforma

```mermaid
classDiagram
    direction TB
    QtObj <|-- Preferences
    QtObj <|-- Colors
    QtObj <|-- VideoAspect
    QtObj <|-- BackStack
    QtObj <|-- AppAccess
    QtObj <|-- FrameHint
    QtObj <|-- ScreenRate
    QtObj <|-- Haptics
    QtObj <|-- Keyboard
    QtObj <|-- Clipboard
    QtObj <|-- SystemGestures
    QtObj <|-- HitTest
    QtObj <|-- LinkKinds
    QtObj <|-- TimeText
    AppBase <|-- AppTranslator
    AppBase <|-- ViewTops
    class Preferences {
        <<singleton>>
        immersive, fullScreenFill, glass…
        language: system (o padrão), en, pt_BR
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
        o idioma do celular
    }
    class appversion {
        <<namespace>>
        o VERSION do build (main.cpp, MediaInfo)
    }
    VideoAspect ..> framepacing : cropsToFill
    VideoAspect ..> Preferences : FullScreenFill
    Colors ..> Preferences : tema
    AppTranslator ..> Preferences : language
    AppTranslator ..> applocale : o padrão do sistema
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
    QtObj <|-- Animations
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

Sem nenhuma das duas raízes, de propósito: as subclasses de `QAbstractListModel` (`MediaList` e as listas, `PlaylistLibrary`, `TileLayout`, `TileRow`, `FileBrowser`, `HomeStream`, `MasonryLayout`, `DownloadManager`, `ReduceManager`), o `PlaylistSearch` (`QSortFilterProxyModel`), o `ThumbProvider` e o `ThumbResponse`, os handlers e plugins de imagem (`QImageIOHandler`/`QImageIOPlugin`), o `FileReader` do `reducemanager.cpp` (`vreduce::Reader`) e as `struct`. Namespaces de funções livres, sem classe: `applocale`, `appversion`, `folderpicker`, `linkprompt`, `logfile`, `thumbpages`.
