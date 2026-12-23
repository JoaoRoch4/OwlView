// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma Singleton
import QtQuick
import io.qt.filenameprovider

QtObject {
    enum Theme {
        Light,
        Dark
    }

    // The theme in use (Colors.light: Settings → Appearance → Theme, or the
    // system's), for Material.
    readonly property int activeTheme : Colors.light ? Config.Theme.Light : Config.Theme.Dark
    // A white icon (icons/*.svg) on the theme's ground: its own white in
    // dark (transparent), the ink in light, #09102b, the Vulkanic Ashes'
    // black (the user's request of 2026-11-24: "deixa os svgs pretos no tema
    // claro"). Icon's tint by default.
    readonly property color iconTint: activeTheme === Config.Theme.Dark ? "transparent" : secondaryColor

    readonly property bool isMobileTarget : Qt.platform.os === "android" || Qt.platform.os === "ios"
    // The Vulkanic Ashes palette, dark and light, and nothing else: Colors
    // (C++, src/colors.h, one enum) holds it and picks the theme's half;
    // these names forward to it (2026-11-23: "coloca menos cores, só as
    // listadas na paleta do vkashes"). The ground is ash-100, never black.
    readonly property color mainColor : Colors.mainColor
    // Text and icons: white in dark, navy in light.
    readonly property color secondaryColor : Colors.secondaryColor
    readonly property color secondaryTextColor : Colors.secondaryTextColor
    readonly property color dimTextColor : Colors.dimTextColor
    // Progress and state, never an action (ash-800).
    readonly property color highlightColor : Colors.highlightColor
    // What is selected: the tab, the place, the chip on show.
    readonly property color activeColor : Colors.activeColor
    // NEW and the counts (vulkan-violet).
    readonly property color badgeColor : Colors.badgeColor
    // The windows' tones: drawers and bars, menus, dialogs.
    readonly property color drawerColor : Colors.drawerColor
    readonly property color menuColor : Colors.menuColor
    readonly property color dialogColor : Colors.dialogColor
    // A frame with no picture yet (ash-300).
    readonly property color frameColor : Colors.frameColor
    readonly property color fieldColor : Colors.fieldColor
    // The current line, a pressed row or chip, a hover.
    readonly property color currentLineColor : Colors.currentLineColor
    // A pressed button.
    readonly property color pressedColor : Colors.pressedColor
    readonly property color errorColor : Colors.errorColor
    readonly property color warningColor : Colors.warningColor
    // Hairlines and borders (ash-500).
    readonly property color ash500 : Colors.ash500
    // The dark scrim behind a dialog (#020202, never a light one).
    readonly property color dialogScrimColor : Colors.dialogScrimColor
    // Over pictures (a frame's name, its duration): dark in both themes.
    readonly property color overlayColor : Colors.overlayColor
    // The player: dark in both themes.
    readonly property color playerColor : Colors.playerColor
    // The player's and the file types' icons: their blue and their purple.
    readonly property color iconEdgeColor : Colors.iconEdgeColor
    readonly property color iconFillColor : Colors.iconFillColor
    // What has played, on the seek bar: the player's icons' blue to purple.
    readonly property color playedStartColor : Colors.playedStartColor
    readonly property color playedMiddleColor : Colors.playedMiddleColor
    readonly property color playedEndColor : Colors.playedEndColor
    // It shines around it too (the theme Vice City).
    readonly property bool neon : Colors.neon
    // gradient-edge's ends: the 2 dp glow on a drawer's top.
    readonly property color vulkanIndigo : Colors.vulkanIndigo
    readonly property color vulkanViolet : Colors.vulkanViolet

    // Light and depth (2026-11-20): one light from the top-left lights the
    // app; shadows fall away from it (to the right and down). A shadow is
    // ash-50 in dark (below the ground, never black) and navy in light, at
    // a quarter of the strength (the design system's shadow tokens): a
    // shadow's alpha times shadowStrength.
    readonly property color shadowColor : Colors.light ? Colors.navy : Colors.ash50
    readonly property real shadowStrength : Colors.light ? 0.25 : 1
    // The player's controls' timing (Animations: ControlsAnim), one for the
    // bars and the seek bar, which move together. Forwarded as plain values,
    // as the colours are: MediaControls can't name the app's types, so it
    // can't read a ControlsAnim (qmllint: unresolved type). Every other
    // movement holds its own kind.
    readonly property ControlsAnim controlsAnim: ControlsAnim {}
    readonly property int controlsDuration: controlsAnim.duration
    readonly property int controlsExitDuration: controlsAnim.exitDuration
    readonly property int controlsSettleDuration: controlsAnim.settleDuration
    readonly property int controlsWait: controlsAnim.waitDuration
    readonly property easingCurve controlsEnterCurve: controlsAnim.enterCurve
    readonly property easingCurve controlsExitCurve: controlsAnim.exitCurve

    // Scrolling with momentum (the user found the lists stiff, 2026-10-17):
    // a flick glides further (Qt's defaults: 1500 and 2500) and the edges
    // give a little (DragAndOvershootBounds) instead of stopping dead.
    readonly property real flickDeceleration : 700
    readonly property real flickVelocity : 6000
    // Screens above and below the window whose thumbnails ask for their
    // pictures (SceneThumbnail, OnScreenImage): a third since 2026-12-20 (the
    // user: "carrega menos thumbnail ... só 1/4 de página ou 1/3"); three
    // from 2026-12-15, one before.
    readonly property real thumbScreensAhead : 1 / 3
    // Screens above and below the window the lists keep their delegates
    // made (cacheBuffer), and so the pictures that came: past the third
    // where they ask, so a scroll back and forth near that edge loads
    // nothing again (the user, 2026-12-20: "toma cuidado pro app também
    // não ficar carregando thumbnail o tempo todo").
    readonly property int listScreensKept : 1

    // A home screen tile's height for its width (HomeTile): the 16:9
    // picture, 6, its name's line (nameSize, CSS's normal line height), 2,
    // the 12 dp line under it. The grids and rows size their cells by it.
    function homeTileHeight(width: real, nameSize: int): real {
        return Math.round(width * 9 / 16) + 6 + Math.ceil(nameSize * 1.172) + 2 + 15
    }

    // An SVG icon in the theme's colours (Icons, C++): all in ink; or, with
    // no ink (transparent), as it is drawn, its blue and purple the theme's.
    // An Image shows it like the SVG itself.
    function paintIcon(source: url, ink: color): url {
        return ink.a > 0 ? Icons.inked(source, ink)
                         : Icons.painted(source, Colors.iconEdgeColor, Colors.iconFillColor)
    }
}
