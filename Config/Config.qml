// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma Singleton
import QtQuick

QtObject {
    enum Theme {
        Light,
        Dark
    }

    property int activeTheme : Config.Theme.Dark

    readonly property bool isMobileTarget : Qt.platform.os === "android" || Qt.platform.os === "ios"
    // The Vulkanic Ashes system's dark values (2026-11-20, stage 1:
    // https://claude.ai/artifact/R6MSLbq6Zs6wCxqzgNTHY9; the light theme is
    // stage 2). The ground is ash-100, never black.
    readonly property color mainColor : activeTheme ? "#131313" : "#FFFFFF"
    readonly property color secondaryColor : activeTheme ? "#FFFFFF" : "#09102B"
    // Grey since 2026-10-16 (it was Qt's green, #41CD52), as in the icons.
    // ash-800 since 2026-11-20 (#9E9E9E before; the five SVGs inked
    // #9E9E9E follow in stage 2).
    readonly property color highlightColor : "#888888"

    // The redesign's colors (Claude Design handoff, variant a, 2026-10-18).
    // Very dark grey where it had black, never OLED black (the user's call):
    // the full screen and the controls' band use mainColor.
    readonly property color drawerColor : Qt.rgba(20 / 255, 20 / 255, 20 / 255, 0.97)
    // A frame with no picture yet (ash-300).
    readonly property color frameColor : "#252525"
    readonly property color popupColor : "#252525"
    // Bars over pictures (a frame's name, its duration): #020202, never
    // black.
    readonly property color overlayColor : Qt.rgba(2 / 255, 2 / 255, 2 / 255, 0.82)
    readonly property color fieldColor : Qt.rgba(1, 1, 1, 0.09)
    // A pressed-in header button, the current place or tab: vulkan-deep,
    // always under white text (10.8:1).
    readonly property color activeColor : "#2d3b6a"
    // The current line in a list.
    readonly property color currentLineColor : Qt.rgba(1, 1, 1, 0.08)
    readonly property color dimTextColor : "#bbbbbb"
    readonly property color secondaryTextColor : "#9a9a9a"
    readonly property color errorColor : "#ff8a80"

    // The rail's names; NEW and the counts (vulkan-violet).
    readonly property color railLabelColor : "#d0d0d0"
    readonly property color badgeColor : "#5a4485"

    // Light and depth (2026-11-20): one light from the top-left lights the
    // app. Glass catches it (sheen, a lit edge), shadows fall away from it
    // (to the right and down) in depthColor (ash-50, below the ground,
    // never black), and the ground glows faintly where it comes from.
    readonly property color depthColor : "#0e0e0e"
    readonly property color lightColor : Qt.rgba(1, 1, 1, 0.05)
    // The glass surfaces' look (tones, shadows, how much shows through) is
    // C++'s, one tree of classes down to Draw (src/drawwindows.h), not
    // colours here (2026-11-23).
    // The dark scrim behind a dialog (#020202, never a light one).
    readonly property color dialogScrimColor : Qt.rgba(2 / 255, 2 / 255, 2 / 255, 0.72)
    // gradient-edge's ends (vulkan-indigo to vulkan-violet): the 2 dp glow
    // on a drawer's top.
    readonly property color edgeStartColor : "#384589"
    readonly property color edgeEndColor : "#5a4485"
    // A panel coming in eases out, one going away eases in (railSlide).
    readonly property int panelEnterMs : 220
    readonly property int panelExitMs : 220

    // Scrolling with momentum (the user found the lists stiff, 2026-10-17):
    // a flick glides further (Qt's defaults: 1500 and 2500) and the edges
    // give a little (DragAndOvershootBounds) instead of stopping dead.
    readonly property real flickDeceleration : 700
    readonly property real flickVelocity : 6000

    // A home screen tile's height for its width (HomeTile): the 16:9
    // picture, 6, its name's line (nameSize, CSS's normal line height), 2,
    // the 12 dp line under it. The grids and rows size their cells by it.
    function homeTileHeight(width: real, nameSize: int): real {
        return Math.round(width * 9 / 16) + 6 + Math.ceil(nameSize * 1.172) + 2 + 15
    }

    // An icon's file for the theme: X_Dark.svg in the dark one, else X.svg.
    function iconName(fileName: string): string {
        return fileName + (activeTheme === Config.Theme.Dark ? "_Dark.svg" : ".svg")
    }
}
