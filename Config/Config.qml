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
    // Dark: black and dark grey, like the playlist panel (it was the demo's navy).
    readonly property color mainColor : activeTheme ? "#121212" : "#FFFFFF"
    readonly property color secondaryColor : activeTheme ? "#FFFFFF" : "#09102B"
    // Grey since 2026-10-16 (it was Qt's green, #41CD52), as in the icons.
    readonly property color highlightColor : "#9E9E9E"

    // The redesign's colors (Claude Design handoff, variant a, 2026-10-18).
    // Very dark grey where it had black, never OLED black (the user's call):
    // the full screen and the controls' band use mainColor.
    readonly property color drawerColor : Qt.rgba(18 / 255, 18 / 255, 23 / 255, 0.94)
    // The drawers in landscape, which fill the screen.
    readonly property color landscapeDrawerColor : "#121217"
    // A frame with no picture yet.
    readonly property color frameColor : "#2a2a2a"
    readonly property color popupColor : "#2b2b2b"
    // Bars over pictures (a frame's name, its duration).
    readonly property color overlayColor : Qt.rgba(0, 0, 0, 0.7)
    readonly property color fieldColor : Qt.rgba(1, 1, 1, 0.09)
    // A pressed-in header button, the current place or tab.
    readonly property color activeColor : Qt.rgba(1, 1, 1, 0.14)
    // The current line in a list.
    readonly property color currentLineColor : Qt.rgba(1, 1, 1, 0.08)
    readonly property color dimTextColor : "#bbbbbb"
    readonly property color secondaryTextColor : "#9a9a9a"
    readonly property color errorColor : "#ff8a80"

    // Scrolling with momentum (the user found the lists stiff, 2026-10-17):
    // a flick glides further (Qt's defaults: 1500 and 2500) and the edges
    // give a little (DragAndOvershootBounds) instead of stopping dead.
    readonly property real flickDeceleration : 700
    readonly property real flickVelocity : 6000
    // How long a finger holds an item (or the paused video) before its menu
    // opens: 0.6 s since 2026-10-18 (the user found 0.2 s too touchy). The
    // scene preview of a video's picture keeps the Image Board Helper's 0.2 s.
    readonly property real menuHoldSeconds : 0.6

    // A home screen tile's height for its width (HomeTile): the 16:9
    // picture, 6, its name's line (nameSize, CSS's normal line height), 2,
    // the 12 dp line under it. The grids and rows size their cells by it.
    function homeTileHeight(width: real, nameSize: int): real {
        return Math.round(width * 9 / 16) + 6 + Math.ceil(nameSize * 1.172) + 2 + 15
    }

    function iconName(fileName, addSuffix = true) {
        return `${fileName}${activeTheme === Config.Theme.Dark && addSuffix ? "_Dark.svg" : ".svg"}`
    }
}
