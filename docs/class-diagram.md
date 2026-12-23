# Diagrama de classes

As classes C++ de `src/` (2026-12-14, `main`, versão 0.1.7-beta), em Mermaid: o GitHub, o VS Code e as páginas do Doxygen (`native maestro B -d`, a página "Diagrama de classes") desenham os blocos abaixo, e o `docs/diagram/class-diagram.html` os deixa interativos. Herança (`<|--`) tirada dos headers e dos `.cpp`; uso (`-->`) tirado de `src/CLAUDE.md` e do código. Um bloco por área, para caber na tela. Os tipos QML (`qml/ui/`, `qml/controls/`, `qml/config/`) ficam de fora, exceto onde um deles é o único que usa uma classe. O `src/reduce/` (o motor MIT do VideoReducer, `vreduce::`) também fica de fora.

## As raízes

O app não tem raiz própria desde a 0.0.11: o `AppBase` e o `QtObj` (as raízes da 0.0.93, pedidas em 2026-11-28) saíram por decisão do usuário de 2026-12-01. Uma classe com o modelo de objetos do Qt herda direto do `QObject` ou de outra base do Qt (`QAbstractListModel`, `QSortFilterProxyModel`, `QQuickImageResponse`, `QImageIOHandler`, `QImageIOPlugin`, `QQuickAsyncImageProvider`…); uma de C++ puro não tem base e só aparece nos blocos abaixo, ao lado do que a usa.

```mermaid
classDiagram
    direction TB
    QObject <|-- Draw
    QObject <|-- Animations
    QObject <|-- Tabs
    QObject <|-- Info
    QObject <|-- BridgeApp
```

Os outros filhos diretos de `QObject` aparecem nas áreas abaixo, cada um ao lado do que usa.

## O que se desenha: Draw, as janelas, a luz (Render, StaticValues)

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
        conhece todas as listas
        grava o que tocou, a fila, as posições
    }
    class PlayerSession {
        playFrom(), playOutside(), resumeQueue()
        videoAspect, fullScreen
    }
    class StateFile {
        MessagePack (.bin, owl::serial) em thread própria
    }
    PlaylistLibrary "1" o-- "*" PlaylistModel
    MediaLists --> PlaylistLibrary
    MediaLists --> HistoryList
    MediaLists --> OnlineList
    MediaLists --> SnapshotQueue
    MediaLists --> DeviceList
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
    PlaylistSearch --> TagScope : as tags da lista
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
    QObject <|-- MediaIndex
    HomeFeed --> HomeStream : models paginados
    HomeFeed --> MediaIndex : o que as pastas têm
    MasonryLayout --> HomeStream
    MediaIndex --> MediaDb : media.db
    QObject <|-- ThumbService
    QObject <|-- ThumbLevel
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
    QObject <|-- ScenePreview
    QObject <|-- SeekPreview
    ScenePreview --> ThumbService : decodificador emprestado
    SeekPreview --> ThumbService
    SeekPreview --> FrameGrabber
    ScenePreview --> FrameGrabber
    FrameGrabber ..> SoftFrames : quadros por software
    QObject <|-- PreviewRub
    QObject <|-- MemoryCare
    QObject <|-- Info
    Info <|-- MediaInfo
    QObject <|-- InfoReader
    class InfoPage {
        <<struct>>
        as seções da janela de info
    }
    InfoReader ..> InfoPage : pageOf() (infowriter.h), sobre o owl::fileinfo
    class InfoWindow_qml["InfoWindow.qml"]
    InfoWindow_qml ..> InfoReader : a janela de info única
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
    class ManagerApp_scriptbridge["ManagerApp (scriptbridge.cpp)"]
    BridgeApp <|-- ManagerApp_scriptbridge
    QObject <|-- DebugBridge
    QObject <|-- OpenWith
    QObject <|-- FileActions
    QObject <|-- BoardLogins
    QObject <|-- TagScan
    TagScan ..> BoardLogins : a chave da API do rule34
    TagScan ..> MediaDb : as tags dos arquivos que já existem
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
```

## A busca e as tags

```mermaid
classDiagram
    direction TB
    class MediaDb {
        media.db (SQLite), um mutex
        instance()
    }
    class TagCache {
        tags.bin, refeito de MediaDb::allTags()
    }
    QObject <|-- SearchService
    QObject <|-- TagSuggestions
    QObject <|-- TagScope
    QObject <|-- SavedSearches
    QAbstractListModel <|-- TagBrowser
    SearchService ..> MediaDb : candidates(), numa thread própria
    TagSuggestions ..> MediaDb
    TagScope ..> MediaDb
    TagCache --> MediaDb
    TagBrowser ..> TagCache : primeiro o cache
    TagBrowser ..> MediaDb
    TagBrowser ..> StateFile : tagwindow
    SavedSearches ..> StateFile
    HomeFeed --> SearchService : a busca da tela inicial
    MediaIndex --> MediaDb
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
    QObject <|-- TimeText
    class ViewTops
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
        format(record) QString
        write(record)
    }
    class std_thread["std::thread"]
    logfile ..> std_thread : grava numa thread própria
    class AppLog {
        <<singleton>>
        logger(), ring()
        setLevelName(name) bool
    }
    AppLog ..> logfile : o sink do arquivo (write)
    Preferences ..> AppLog : logLevel (main.cpp)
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

Com outra base que não o `QObject` direto, ou sem base: as subclasses de `QAbstractListModel` (`MediaList` e as listas, `PlaylistLibrary`, `TileLayout`, `TileRow`, `FileBrowser`, `HomeStream`, `MasonryLayout`, `TagBrowser`, `DownloadManager`, `ReduceManager`), o `PlaylistSearch` (`QSortFilterProxyModel`), o `ThumbProvider` e o `ThumbResponse`, os handlers e plugins de imagem (`QImageIOHandler`/`QImageIOPlugin`), o `FileReader` do `reducemanager.cpp` (`vreduce::Reader`), as classes de C++ puro (`AppLog`, `AppTranslator`, `MediaDb`, `TagCache`, `Render`, `TextValues`, `ViewTops`…) e as `struct`. Namespaces de funções livres, sem classe: `applocale`, `appversion`, `folderpicker`, `linkprompt`, `logfile`, `thumbpages`.
