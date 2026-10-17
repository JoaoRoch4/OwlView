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

    // Scrolling with momentum (the user found the lists stiff, 2026-10-17):
    // a flick glides further (Qt's defaults: 1500 and 2500) and the edges
    // give a little (DragAndOvershootBounds) instead of stopping dead.
    readonly property real flickDeceleration : 700
    readonly property real flickVelocity : 6000

    function iconName(fileName, addSuffix = true) {
        return `${fileName}${activeTheme === Config.Theme.Dark && addSuffix ? "_Dark.svg" : ".svg"}`
    }
}
