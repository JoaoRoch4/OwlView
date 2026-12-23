# The app's design

[Português](design.md) · **English**

The visual rules that apply on every screen. Read them before touching the UI. The colours, the dark theme and the icons are in the "Convenções de UI" (UI conventions) section of `CLAUDE.md`; the look (glass, depth, light from the top-left corner) comes from the user's Vulkanic Ashes handoffs.

## Everything in layers, each tab with the whole space

User's rule, 2026-11-20: **"tudo em cima do outro, priorizando o espaço para cada aba ter o máximo de espaço sem achatar com outro elemento"** (everything on top of each other, prioritising space so each tab gets as much room as possible without being squashed by another element).

- **A tab's content fills the whole screen.** The list, the grid or the video runs edge to edge and top to bottom. No bar, header, rail or panel takes space from its layout.
- **Bars, headers and rails float on top,** as layers: glass (`GlassSurface`, with the content below as `backdrop`) and a shadow underneath. Never an item of a `ColumnLayout`/`RowLayout` that pushes or shrinks the content.
- **The content runs under the layer** and only reserves the layer's space at the start of the list while the layer is showing: `topMargin` (or a `topInset`) equal to the layer's height × `shown`. When the layer hides, the content moves up into its place.
- **Opening or closing a layer never re-lays out the content:** the columns, the size of the tiles and the scroll position stay the same. The layer slides (`y`) and fades (`opacity`); the content below changes neither width nor height.
- **Layers hide when not in use** (`IdleHide`): a moment after the last touch. They come back with a scroll up or a pull at the top of the list. An open search or a menu of the layer keeps them up.
- **A layer is separated from what is below it by its shadow, not by a dark veil.** No overlay that darkens the whole screen behind a panel, a bar or the video controls (AutorTodo: "na barra lateral usar uma sombra em vez de overlay escuro" (use a shadow instead of a dark overlay on the side bar), "sem overlay que escurece o vídeo" (no overlay darkening the video)). The open Home rail no longer darkens the content: its shadow deepens as it opens (`RailShade.qml`). The video controls: the floating panel (portrait and landscape) casts a shadow on the video, with no veil (`ControlsSurface.qml`); the fixed bar, in both orientations, keeps the veil, by the user's choice ("deixa o véu nos controles fixos" (keep the veil on the fixed controls)).
- **Calculations that depend on the top of the list discount the layer.** A list's saved position is the first item **below** the layer, and a restored position sits below it, not hidden underneath (`TileView.topSourceRow()`/`showSourceRow()`).

### Where this already applies

| Layer | File | The reserved space |
|---|---|---|
| The Home top line | `HomeScreen.qml` (`topLine`) | `listTop` → the lists' `topInset` |
| The rail (mini and open) | `HomeRail.qml`, the shadow in `RailShade.qml` | none: it floats over the grid, which is not re-laid out |
| The file drawer header (buttons, places, search) | `FileBrowserPanel.qml` (`headerBar`) | `headerRoom` → the list's `topMargin` |
| The playlist drawer header (buttons, tabs, search) | `PlaylistInfo.qml` (`headerBar`) | `headerRoom` → the list's `topMargin` |
| The tag suggestions under a search bar (Home, playlist, files) | `TagSuggestionList.qml` (menu glass, `DrawMenu`) | none: it floats over the list while the bar has focus |

In the Downloads and Conversions tabs of the file drawer, the header is always shown, and the column starts below it.

### For a new layer

1. Put the layer as a sibling of the content, after it in the file (so it sits on top), never inside its layout.
2. Glass: `GlassSurface { draw: DrawBar {}; backdrop: <the content> }`. The `backdrop` is never an ancestor of the layer, or the effect samples itself.
3. Shadow: `BarShadow { anchors.top: parent.bottom; shown: … }`.
4. Hiding and coming back: `IdleHide`, `y: -height * (1 - shown)`.
5. The content: `topMargin: <height> * shown`.
6. Test it through the screen (project rule): the content starts under the layer, the first item sits below it, and it moves up when the layer hides. Example: `tst_ui_drawer::theListRunsUnderTheHeader`.
- **What is covered isn't drawn** (the user, 2026-12-22: "investiga o redesenho do vídeo atrás da Home e faz otimizações"). In Qt Quick a change to any item has the whole window drawn again, even under an opaque one. The seek bar follows the player's position, which changes dozens of times a second: a song under Home cost 8 s of CPU every 4 s (150 ms after). What lies under Home gets `covered: home.visible` and goes (`VideoStage`, `PlayerControls`), and what follows the player stops while unseen (`PlaybackSeekControl.seen`). In sight, the bar moves a pixel at a time. The test is `tst_ui_seekbar`.

## Windows: a class tree down to `Draw`

Since 2026-11-23 (user's request: "sem mais cada janela uma classe isolada" (no more each window an isolated class), "faz cada coisa ter uma classe … virtual até chegar na classe Draw" (make each thing have a class … virtual all the way up to the Draw class), "as limitações do qml joga pra c++" (push QML's limitations to C++)), no window picks its own look. How it looks comes from a C++ class (`src/presentation/style/draw.h`, `src/presentation/style/drawwindows.h`), and QML only draws:

```
QObject                  (docs/class-diagram.md)
└── Draw                 (abstract: radius, tone, shadow)
    └── DrawWindows      (abstract: the glass, the same for all: slider transparency, blur, reach, saturation)
        ├── DrawModal    (abstract: every modal; while it is open nothing behind takes a touch)
        │   ├── DrawDialog   radius 16, deep shadow, top light → AppDialog and children (InfoWindow, ErrorPopup…)
        │   │   ├── DrawTagWindow  the dialog's glass, up to 324×680 dp → TagWindow
        │   │   └── DrawLogWindow  the same, wider → LogWindow, BridgeLogWindow
        │   ├── DrawMenu     radius 4, ash-400 → SmoothMenu (the default: the sort and view menus), the rate popup, TagSuggestionList (its glass only)
        │   └── DrawContextMenu  (abstract: the DrawMenu glass, denser shadow, the rows of a held item's menu)
        │       ├── DrawItemMenu   280 dp → a held item's menu (ItemActions, PlaylistTabs, HomePlaylists, DownloadsView)
        │       └── DrawVideoMenu  296 dp → the paused video's menu (UiMain's ItemActions) and AspectMenu
        ├── DrawPanel    square, top light, glow              → the drawers (MediaDrawer)
        ├── DrawScreen   the whole screen, no shadow, glow    → the tabbed windows (TabWindow: SettingsPanel)
        ├── DrawBar      square                               → rail, Home top line, drawer headers
        └── DrawControls square, or 22 floating               → the player's bar, no blur
```

- **There is a single renderer:** `GlassSurface { draw: DrawX {} }`. A `Popup`/`Menu` uses it as `background:`; a panel puts it underneath the content. No `RectangularShadow`, tint or gradient of its own in a window.
- **The player's progress** (the user, 2026-12-23: "Azul e roxo e faz deitado tambem"): what has played goes from `playedStartColor`, through `playedMiddleColor`, to `playedEndColor`, the blue and the purple of the bar's icons. They are the colours of the `CustomSlider`'s fill (`fillStart`, `fillMiddle`, `fillEnd`); without them it is grey, as the transparency in the Settings.
- **Every modal is a `DrawModal`** (the user, 2026-12-22: "cria uma classe filha de draw, chamada modal, que ela vai ser a base para todos os modais do programa"). `Popup`'s `modal: true` wasn't enough: a drag that began on a list inside the modal still reached the `DragHandler` and `PinchHandler` behind, because Qt looks for them under the finger without asking the popup. Now the popup tells its `draw` that it is open (`draw.open`), the `Modals` singleton counts, and the whole `UiMain` has `enabled: !Modals.open`. A menu lets the screen go when it starts to close (`DrawModal::letGo()`), not when the fade ends: the tap right after a choice is already for what is behind. A dialog holds it until it is gone, as Qt does. A new modal is an `AppDialog` or a `SmoothMenu` with its kind as `draw:`, never a bare `Popup`. Whoever draws `opacity: enabled ? …` reads its own condition, not `enabled`, which also falls when a modal opens. The test is `tst_ui_modal`.
- **A still modal's glass isn't drawn again** (2026-12-22): once open the blur stays as it is (`GlassSurface.still`) instead of being made each frame; a change of size runs it for 300 ms. The long lists' text (log, info, tags) is `Text.NativeRendering`: drawn as curves (`DrawText`), 20 lines took 25 ms a frame against 1 ms (measured on a PC, in software).
- **"Virtual" is C++:** each type overrides the virtual functions of `Draw`/`DrawWindows`. In QML you can't override a function (qmllint's compiler category would get dirty), and a `Popup` can't inherit from an `Item`. That's why the tree is C++. QObject classes can't be templates (moc doesn't read them).
- **There is a single transparency:** `Preferences::glassTransparency` (from 0 to 0.8, step 0.05, default 0.2), the slider in Settings → Appearance.
- **Both drawers are children of `MediaDrawer.qml`** (user's request: "faz as duas gavetas serem filhas da mesma classe garantindo consistência" (make both drawers children of the same class, ensuring consistency)): the frame, the glass, the hiding header and the list area live in it; `PlaylistInfo` and `FileBrowserPanel` only supply `headerItems` and `body` (and the file one, `fromLeft`, `bodyTop`, `headerKept`).
- **Every colour that changes with the theme notifies:** QML reads a `CONSTANT` property only once. Until 2026-11-24, `baseColor`, `lightColor`, `edgeColor` and `depthColor` were `CONSTANT` and didn't follow a theme change while the app was open; `tst_draw` (`whatTheThemeChangesNotifies`) now fails any property that differs between themes without a `NOTIFY`. The top glow (`glowStart`, `glowEnd`, `glowWidth`; 0 = none) belongs to `DrawWindows`, and each window draws it on top of its own layers.
- The speed popup (`MediaControls`) still draws its own background: `GlassSurface` lives in the `Ui` module, which imports `MediaControls`, not the other way round.

## Text: `DrawText`, a child of `Draw`

Since 2026-11-29 (user's requests: "crie uma classe text filha de draw contendo vários métodos de formatação como bold, italic, font, size, color, opacity, shadow, transparency, sublinhado, marcado, hyperlink e outras" (create a text class, child of draw, with several formatting methods such as bold, italic, font, size, color, opacity, shadow, transparency, underline, highlight, hyperlink and others), "no qml só passa a variável que vem de uma classe de armazenamento de texto constexpr" (in QML just pass the variable that comes from a constexpr text storage class), "cria uma versão claro" (make a light version), "ou só redesenha o text" (or just redraw the text)), a text's style comes from a C++ tree (`src/presentation/style/drawtext.h`) and its numbers from a class made only of `constexpr` (`src/presentation/style/textvalues.h`):

```
QObject
└── Draw
    └── DrawText           (abstract: font, colour, states, transparency, opacity, shadow, underline, strikeout, highlighter, link colour)
        ├── DisplayText          22 medium     the Home title
        ├── PromptText           24            the empty player's "Click here"
        ├── TitleText            18            the title of a dialog, popup or window
        ├── HeadingText          18 bold       the title of a panel (Info, Playlists, Rename)
        ├── NameText             16            the name of a row (folder, playlist), a field
        ├── StrongNameText       16 bold       the playlist above its list
        ├── BodyText             15            a setting, an option, a value, a field
        ├── HintText             15 grey       what is empty, an explanation
        ├── SubheadText          15 bold, the emphasis: the Info blocks
        ├── ButtonText           15 medium     a dialog's button
        ├── SmallText            14            the name of a compact row, an option
        ├── SecondaryText        14 grey       the second line, "Copied"
        ├── ActionText           14 medium     "Copy all"
        ├── DetailText           13 grey       the line under a name (the count)
        ├── ChipText             13 medium     a chip, a place, the rail's names
        ├── TabText              13 medium, UPPERCASE: a playlist's tab
        ├── LabelText            13 medium, UPPERCASE, spaced, grey: section, tab
        ├── MonoText             13 monospace: the token
        ├── CaptionText          12 grey       a detail, a subtitle, a count
        ├── FigureText           12 grey, tabular figures: a duration in the list
        ├── NewBadgeText         10 bold, spaced, the background colour: NEW
        ├── LinkText             15 the link colour, underlined
        ├── MarkedText           15 with a highlighter behind ("marcado", highlighted)
        │   over an image, the video or a dark pill: white in both themes
        ├── BadgeText            11 with shadow
        ├── PictureText          15 a tile's name, the speed
        ├── SmallPictureText     13 a small tile's name
        ├── ToastText            14 the toast
        ├── ClockText            14 bold       the times, the seek bubble
        ├── SmallClockText       13 bold       the compact bar's times
        ├── TagText              12 medium     a tile's chip
        ├── PictureCaptionText   12 faded      a download's detail
        ├── DurationText         11            a thumbnail's duration
        ├── CoverCountText       16 bold       the count on a playlist's cover
        ├── GestureText          22 bold       a gesture's value, the restart
        ├── CountText             9 bold       a tab's count (on the violet)
        └── SmallCountText        8 bold       the rail's count
```

- **The numbers are `constexpr`, the colours can't be:** `QColor` isn't `constexpr`, so each style (`TextStyle`) stores the palette role (`Colors::Color`), and the table supplies its half: `TextValues::kDark` uses the dark half, `TextValues::kLight` (the light version: the dark one with links in indigo, the highlighter in mist and the badge shadow strengthened) uses the light half. A text over an image (`overPicture`) uses the dark half in both themes, like the overlay.
- **A theme change only redraws the text**, without restarting the app: the classes emit `styleChanged` on the theme and on the system scheme, like the windows, and the QML bindings read the other table.
- **In QML you only pass the variable:** `DrawnText { look: BodyText; text: … }` (`qml/ui/widgets/DrawnText.qml`: the font, the colour, the opacity, the link colour, the highlighter behind the letters and the shadow) or, on an existing `Text`/`Label`, `font: BodyText.font; color: BodyText.color`. The types are QML singletons: they hold no state, and a text lives in each delegate of a list.
- **The app's texts are these types** (since 2026-11-29, the migration of the 124 texts that QML wrote by hand): each type is a combination QML used (size, weight, uppercase, spacing, family, figures, colour and whether it sits over an image), checked text by text against the old QML, so nothing changed on screen. That's why there are many types and some are nearly the same (18-size titles in normal and bold, errors in 12, 13, 14 and 18): unifying them is a visible change, which is the user's call. Six were left out: the menus whose size already comes from C++ (`AspectMenu`, three from `ItemActions`: `root.look.textSize`) and the `HomeTile` name (its `nameSize` also sets the tile's height).
- **A type's font only states what the style changes** (the rest stays unresolved in the `QFont`), as the `font.pixelSize:` lines did: a `Label` resolves the rest where it is, so the name inside a Material button keeps the button's medium weight; a `Text` takes the app's.
- **States, the same letters in another colour:** `strongColor` (what is chosen or current, the ink), `quietColor` (grey), `dimColor` (what is not chosen), `errorColor` and `highlightColor`, each in the theme's half, or in the dark one over an image: `color: root.current ? SmallText.color : SmallText.dimColor`. That way a text that changes colour doesn't double the number of types.
- **Transparency and opacity:** transparency belongs to the letters (the colour's alpha); opacity belongs to the whole text (`Item.opacity`, shadow and highlighter together).
- **"Marcado" (highlighted) is a highlighter:** a rectangle behind the letters, with corners of the `Draw`'s `radius` (`StyledText` has no background colour).
- **The formatted pieces** (`inBold`, `inItalic`, `inUnderline`, `inStrikeout`, `inColor`, `inLink`) build `StyledText` and escape their text (a file's name is never markup), so they sit side by side, never one inside another. `DrawnText` is plain text by default; a text made of pieces says `textFormat: Text.StyledText`, and a tap on a link opens it outside the app.
- **The shadow** is the `Draw`'s (away from the lamp, like every shadow), drawn by a `MultiEffect`: only on texts over images (`BadgeText`), because it is expensive in every delegate.
- **All text is vector** (user's choice, 2026-11-29: "texto vetorial sem perda … sem pixels truetype" (lossless vector text … no TrueType pixels), "CurveRendering"): the TrueType curves drawn directly on the GPU (`Text.CurveRendering`, from Qt 6.7), sharp at any size and zoom, with no glyph atlas (Dear ImGui rasterises TrueType into a pixel atlas; Qt's default, `QtRendering`, is a distance field, with artefacts at large sizes). `main.cpp` sets curves as the window's default before QML (`DrawText::drawEveryTextAsCurves()`), which also catches the texts no type draws (the seven left out, the ones without their own size); the `vector` field of each `TextValues` style (on for all) turns off a single type, going back to the distance field, if its small letters look worse as curves.

## Motion: the `Animations` class

Since 2026-11-24 (user's request: "cria a classe animations" (create the animations class), "deixa as animações mais para o lado do cpp e o qml só reproduz" (move the animations more to the C++ side and QML just plays them), "porque quando você digita um valor fixo no qml fica super difícil achar depois" (because when you type a fixed value in QML it's really hard to find later)), no motion number is written in QML. The numbers live in a C++ class tree (`src/presentation/style/animations.h`), like the `Draw` one: the duration and the enter and exit curve, how long the thing stays before leaving on its own (`waitDuration`), how much it turns (`turn`) and how many times it repeats (`loops`). QML only plays: Qt's animations (`NumberAnimation`, `ColorAnimation`, `Behavior`) still run at the screen's pace, but every value comes from the class.

```
QObject
└── Animations            (abstract: times and curves; linear by default)
    ├── SlideAnim             (abstract: enters decelerating, leaves accelerating)
    │   ├── WindowSlideAnim   250 ms             → the drawers (PlaylistInfo, FileBrowserPanel)
    │   └── BarAnim           220 ms, hides 1 s  → the lists' header (IdleHide)
    │       └── RailAnim      folds 2 s, hides 5 s → the Home rail
    ├── ControlsAnim          1 s, hides 3 s     → the controls over the video (Config.controlsAnim)
    ├── IconAnim              150 ms, turns 180° → the switch, the SettingsChoice arrow
    ├── FadeAnim              200 ms, stays 1.5 s → the "Copied"/"Done" notices
    ├── SpinAnim              900 ms, 360°, endless → the loading-folder spinner
    ├── ScrollAnim            350 ms             → back to top (ScrollTop)
    ├── TabAnim               160 ms             → the open tab: the glow and the colour arrive (TextTabs, PlaylistTabs)
    ├── NoticeAnim            (abstract: appears at once, hides on its own)
    │   ├── ErrorNoticeAnim   stays 5 s          → the error popup (ErrorPopup)
    │   ├── ToastAnim         2.6 to 3.2 s       → the Toast, by the text's length (waitFor)
    │   ├── ReturnOfferAnim   stays 6 s          → the return after scrubbing a thumbnail (ReturnButton)
    │   └── RestartOfferAnim  stays 4 s          → back to the start of a resumed entry (RestartButton)
    ├── GestureAnim           the gestures over the video (VideoGestures): 2× in 400 ms, second
    │                         tap within 300, tap under 250, scrub after 250,
    │                         swipe under 600, the badge for 700
    ├── RubAnim               hold 200 ms        → a thumbnail's preview (SceneThumbnail)
    └── PaceAnim              (abstract: merges quick events into one; nothing moves)
        ├── SearchPaceAnim    150 ms             → the Home search, when typing stops
        ├── ScrubPaceAnim     150 ms             → dragging on the video: at most one seek every
        └── ThumbCheckPaceAnim 200 ms            → the loading thumbnail checks whether it is on screen
```

- **How QML uses it:** `readonly property XAnim anim: XAnim {}` inside the animation or the component, and `duration: anim.duration`, `easing: anim.enterCurve`. When the direction matters, `anim.durationFor(entering)` and `anim.curveFor(entering)`: opening, showing and arriving are "entering".
- **`MediaControls` can't see the app's types:** `Config` holds the `ControlsAnim` and passes its values on as plain values (`Config.controlsDuration`, `controlsEnterCurve`, …; `int` and `easingCurve`), as it does with the colours. A `ControlsAnim` read directly from there gave "unresolved type" in qmllint. A single instance serves the bar and the seek bar, which move together.
- **A new motion:** a new class in the tree (or a new value in an existing one), a test in `tst_animations`, and QML reading from it. No `duration: 300` in QML.
- **The waits too** (user's request, 2026-11-24: "pode levar as esperas pra classe animations" (you can move the waits to the animations class)): what appears and hides on its own is a `NoticeAnim`, and the gesture times are the `GestureAnim` (the same as the Image Board Helper's `installVideoGestures`). The hold that opens a paused video's menu is a user setting (`Preferences::holdSeconds`) and stays there. The gesture distances (10, 20, 60 and 90 px) aren't time and stay in `VideoGestures`.
- **The grouping delays too** (user's request, 2026-11-24: "pode levar os atrasos de agrupamento também" (you can move the grouping delays too)): they are a `PaceAnim`. With them, no time is written in QML; the numbers left in the gestures and the lists are distance (px), not time.

## Colours: the `Colors` class and light mode

Since 2026-11-23 (user's requests: "cria a classe colors que já armazena a paleta do app e do estilo vkashes" (create the colors class that stores the app's palette and the vkashes style's), "cria um modo claro" (create a light mode), "coloca menos cores, só as listadas na paleta do vkashes" (use fewer colours, only those listed in the vkashes palette), "põe as cores dentro de um enum" (put the colours inside an enum), "troca o white de fundo por clearglass" (replace the white background with clearglass), "e cria o darkglass com a mesma lógica" (and create darkglass with the same logic)), every colour in the app is one of the 45 in the `Colors::Color` enum (`src/presentation/style/colors.{h,cpp}`), transcribed from the "Paleta" (Palette) artboard of https://claude.ai/artifact/DNCjt3whAMbhijz7EWqdQn: the ash ramp (9), the Vulkan tones (8), the two glasses (`ClearGlass`, `DarkGlass`) and the app's 26 roles. A table holds the dark and the light half of each one; `Colors::of(Colors::X)` gives the one for the theme in use.

- **The theme** is `Preferences::theme` (Dark, Light, Follow system, Vice City, Monochrome; Settings → Appearance → Theme). `Colors::lightTheme()` reads it on every query, so C++ (the `Draw` tree) and QML always see the same thing.
- **Vice City and Monochrome** (the user, 2026-12-23: "Deixa como um tema", "tambem um tema monocromatico preto e branco e cinza") are the dark theme with a short table of their own colours (`kNeon`, `kGreys` in `colors.cpp`); the rest comes from the dark half. Vice City turns what has played and the lit edges (`playedXColor`, `glowXColor`) blue, purple and pink, and they shine around them (`Colors.neon`). Monochrome turns everything coloured grey, but for errors and warnings, the icons' two tones included (`iconEdgeColor`, `iconFillColor`). A new theme is another such table. The ground stays the app's dark grey, never pure black.
- **The lit line** along a window's top is `EdgeGlow { draw: … }`, one for the player's bar, the drawers and the Settings.
- **QML reads** `Colors.<role>` (the singleton) or `Config.<role>`, which only passes on palette names; `Config.activeTheme` follows the theme (`Material.theme`). No new colour in QML: a touch is `currentLineColor`/`pressedColor`, a border `ash500`, a faded name `secondaryTextColor`.
- **The glass is a palette material:** windows have `DarkGlass` in dark and `ClearGlass` in light (never opaque white), each with its own alpha (0.85); the transparency slider multiplies on top. With the glass turned off, the tone without the alpha.
- **Shadows:** `Config.shadowColor` (ash-50 in dark, navy in light) with the alpha times `Config.shadowStrength` (1 in dark, ¼ in light).
- **Stay dark in both themes:** the player, what sits over images (cards, name strips, toasts) and the veils; there white stays white. A faded text over them reads the dark half, whatever the theme: `Colors.dark(Colors.DimTextColor)` (the `MediaTile` name strip).
- **The icons** (user's request, 2026-11-24: "deixa os svgs pretos no tema claro" (make the SVGs black in the light theme)): the standalone SVGs in `qml/ui/icons/` are white; `Icon` (and `HeaderButton` and `CircleButton`, which use it) has `tint: Config.iconTint` by default, transparent in dark (the SVG's white) and `#09102b` in light, the ink's navy, which is the palette's "black". An icon over the player or over an image's overlay says `tint: "transparent"` (`TopCorner`, `ReturnButton`, the `HomePlaylists` count). `tst_ui_lighttheme` checks the text and the icons in both themes.
- **The theme paints the icons** (the user, 2026-12-23: "faz a troca de cor dos ícones agora" (do the icons' colour change now)): each icon is a single file, drawn in white or in the player's blue and purple (`#21A1DE`, `#5B2067`). `Icons` (C++, `icons.cpp`) reads the SVG, puts the theme's colours in place of those two (or a single ink all over) and Qt draws it; the address is `image://icon/<colours>/<file>`, and a new theme repaints them by itself. QML only calls `Config.paintIcon(source, ink)`, as `Icon`, `BarButton` and `FileIcon` already do. There are no `_Dark.svg` variants any more, and no effect on the GPU. A theme gives the icons its colours with two lines in its table (`IconEdgeColor`, `IconFillColor`). Checked by `tst_icons` and `tst_ui_fileicons`.
- **The icons are Phosphor Duotone's** (the user, 2026-12-23: "Usa o Phosphor Duotone Icons" (use the Phosphor Duotone Icons); MIT, through SVG Repo): a new icon comes from the same pack, with `width`/`height` 24, `fill="#FFFFFF"` and the credit comment the others have; the second tone is the SVG's own opacity, which the theme's ink keeps. The user's drawings stay: the player bar (`icons/bar/`), the file types (`icons/types/`), `file_drawer.svg` and `playlist.svg`. The credit and the licence are in Settings → Credits (`Credits`, C++).
- **Info, Quit and the Credits** (the user, 2026-12-23: "Falta um botão de info na barra, creditos pra todo mundo e botao sair que encerra o app" (an info button is missing on the bar, credits for everyone and a quit button that ends the app), "Info é mais a parte tecnica" (Info is more the technical part), "Os creditos ficam nas config" (the credits stay in the settings)): the Home's rail ends in Info and Quit. Info is the info window with no file (`InfoWindow` with `alone`), with `AppInfo`'s sections (C++): the app, the phone, the system, the GPU, the decoders and each library's version. Quit is the command `quit` (`closeApp()`, the same as the notification's Close) and asks only while a download or a conversion is under way. The Credits have everyone: the libraries come from vcpkg at configure time (`cmake/credits.cmake`: name, version, licence, GitHub and the authors' text), and the rest is a line in `credits.cpp`, with the owners of the tools, languages and trademarks (`Credits::owners()`). At the end, the author's notice about AI. Checked by `tst_appinfo`, `tst_ui_appinfo` and `tst_ui_credits`.
- **Each folder has the icon of what it holds** (the user, 2026-12-23: "cada pasta você pega um SVG que representa ela" (for each folder you take an SVG that represents it)): `FolderIcons` (C++) picks it by the words of the name, without accents or capitals, in English and Portuguese; what the files are comes before the app they came from ("WhatsApp Video" is a film). A new word is a line in `kWordIcons`, a new icon a file in `icons/folders/`. With no known word, the plain folder. Checked by `tst_foldericons` and `tst_ui_foldericons`.
- **No emoji or symbol as text in the interface** (user's request, 2026-11-24: "identifica todos os emojis usados na UI e os substitui por SVG" (find all the emojis used in the UI and replace them with SVG), "pra deixar o app bem mais limpo e elegante" (to make the app much cleaner and more elegant)): ✕, ▶, ⏸, ↺, ✓, +, 🕘, 🌐, 📱 and ≡ are SVGs in `qml/ui/icons/` (white, from Phosphor Duotone as the others), shown by `Icon`. Tiles and rows say `actionIcon` (the icon's name), not `actionText`; the badge over the video is `VideoGestures.showIcon()`. `tst_ui_icons` reads the app's QML from the resources and fails a new emoji. Numbers stay as text ("1.0x", "−10 s", the "×" in dimensions).

## Tabs: the `Tabs` parent class

Since 2026-11-24 (user's request: "faz a janela própria de configurações com abas e cria a classe mãe tabs para todas as abas" (make the settings its own window with tabs and create the tabs parent class for all tabs); design in the "Configurações" (Settings) and "Barra de abas universal" (Universal tab bar) artboards of https://claude.ai/artifact/DNCjt3whAMbhijz7EWqdQn), the state of every tab bar belongs to a C++ class, `Tabs` (`src/presentation/ui/tabs.{h,cpp}`): `current` (the open tab's key), `currentIndex`, `entries` (`tabEntry`: key, title in `tr()`, icon, count), `first` (where Back goes back to) and `tap(key)`, which opens another tab or, on the tab already open, emits `reselected` (the list goes back to the top). No bar keeps its own tab. A type only states its tabs (`entriesNow()`) and calls `refresh()` when they change; on a language change (`QEvent::LanguageChange`), the titles are rebuilt.

- **`SettingsTabs`:** the ten settings sections; `conversions: false` (no MediaCodec) removes Conversions, and if it was open, the first one opens.
- **`TabWindow.qml`:** a window of its own that fills the screen (`DrawScreen`), with a header (← and title), the `TextTabs` bar and the open tab's page, which scrolls. The pages are its children, each `visible` while its tab is open; another tab, or a tap on the open one, starts from the top. The ← emits `backTapped`, which `UiMain` connects to Back. `SettingsPanel` is a `TabWindow`, and `BackStack` keeps its tab and reopens it.
- **`TextTabs.qml`:** the text tab bar (titles in uppercase; the open one in the ink, over the 2 dp glow from indigo to violet; the others in `secondaryTextColor`; a touch in `currentLineColor`). It slides sideways when the tabs don't fit, keeping the open one in view.
- **`FileTabs` and `IconTabs.qml`:** the file drawer's tabs (Files, Downloads, Conversions) as icons in the header; `IconTabs` is a `Repeater` of `HeaderButton`, whose buttons go straight into the header's `RowLayout` and narrow along with the others. The open one is lit and in the ink, and what is in progress is counted in a violet badge (`badgeColor`, white text in both themes; `downloadCount`/`conversionCount`). `FileBrowserPanel`'s `tab` is now the key (`"files"`, `"downloads"`, `"conversions"`), not a number.
- **`HomeTabs`:** For you, Folders, Playlists, the first three rows of the rail (`HomeRail`, a `Repeater` over the `entries`); a tap on one of them goes to `Tabs.tap()`, and `chosen` is left for the actions (search, player, drawers, link, settings). `HomeScreen`'s `tab` only reads `current`; the tab again leaves the folder or goes back to the top (`reselected`). The rail's badge is also the violet one.
- **`MediaLists` is a `Tabs`:** the playlist drawer's cards (History, Online, Device, with the `history`, `globe` and `smartphone` icons, and one tab per playlist, with name and count, rebuilt on every library change); `current` is the shown tab (`shownTab`/`showTab()` remain, by the name the app knew), and a tap (`tap`) on a card shows the list or, on the one already shown, emits `reselected`. The playlist cards are still drawn from the library model (dragging, holding, "now playing"). Since closing a playlist before the shown one removes the row before announcing the new index, `MediaLists` answers `whenMissing() = Keep`: the tab never passes through History on the way.
- **Today every tab bar goes through `Tabs`:** the settings, the file drawer, the Home rail and the playlist cards. `setCurrent` and `whenMissing` are virtual: the type that has more to do when a tab opens (`MediaLists`: saving, showing in the library) does it there.
## The launcher icon

Since 2026-11-24 the icon is the app's own (the user's request: "um quadrado em perspectiva e vários painéis atrás, para mostrar o app de painéis um em cima do outro" (a square in perspective and several panels behind it, to show the app of panels on top of each other)). It's three frosted glass panels close together, like the app's layers. The front one is grey (ash) and carries the ▶; the ones behind are red, from pink to crimson (the `errorColor` tone; the user chose red for the app after seeing it in debug). The light comes from the top right (the user's diagrams): the top and right edges light up, the top-right corner reflects, the left side darkens, and the stack casts a shadow on the ground, down and to the left. The design was made on the "Logo" artboard of the design canvas.

- **Scratched glass:** each panel has fine scratches (the user's request: "um pouquinho arranhada para parecer vidro mesmo" (a little scratched to really look like glass)), most in the same direction, as if from a wiped cloth, and a few loose ones. They brighten on the light side. It's the same drawing turned a different way on each panel, with the strength in `scratch` in the script.
- **Why PNG:** the glass needs blur, grain and scratches, which a vector drawable doesn't have. The front layer is one PNG per density (108 dp: from 108 to 432 px), generated from `android/launcher/foreground.svg.in` by `android/launcher/make_icons.py` (rsvg-convert). The background is the colour `#131313`, the same one the glass was drawn on: each panel's frost is painted on it, so the two must match.
- **Scale:** the launcher shows only the middle 72 dp and crops it to a circle of about 66. The `SCALE` (0.78) keeps the corners of the stack inside that circle.
- **One icon per package:** in `.debug` the front square is red too, all of it; `.reldebug` (`.relDbg` until OwlView) is the app's one in green. The ▶ and the shape are the same in all three, so they remain the same app. The colours are in the script's `PACKAGES`, and the PNGs go to `res-debug/` and `res-reldbg/`. Since both are Gradle's `debug` build type, CMake writes which folder to use (`debugRes` in `qtmediaplayer.properties`).
- **Themed icons (Android 13+):** the monochrome layer (`monochrome.svg.in`) is the silhouette: the solid front with the ▶ cut out and the edges of the two behind. It's the same in all three packages, because the launcher only uses the alpha and paints with the theme colour.
- **Changed a colour or an SVG:** run `python3 android/launcher/make_icons.py` and commit the PNGs.

## Shadows

- **Always soft:** `RectangularShadow` (`QtQuick.Effects`), whose falloff the shader computes, and not gradients with stops, which show steps in the dark tone (the user, 2026-11-20: "suaviza as sombras, estão com um aspecto de escada" (soften the shadows, they look like a staircase)).
- A bar's shadow is `BarShadow`, which has a pixel test in `tst_ui_glass` (each row a little lighter than the one above).
- The shadow leaves together with its layer (`shown`) and never lags behind.
- Never pure black: the shadows' colour starts from `Config.depthColor`.
