// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Effects

// An SVG icon at its size, optionally tinted: the folder icons are drawn in
// currentColor, which comes out black, and the drawers' inactive tabs are
// grey (as Qt's File System Explorer example colors its icons).
Item {
    id: root

    property url source
    property int size: 20
    // Transparent: the icon's own colors.
    property color tint: "transparent"

    implicitWidth: size
    implicitHeight: size

    Image {
        id: image

        anchors.fill: parent
        source: root.source
        sourceSize.width: root.size
        sourceSize.height: root.size
        fillMode: Image.PreserveAspectFit
        visible: root.tint.a === 0
    }

    MultiEffect {
        anchors.fill: image
        source: image
        visible: root.tint.a > 0
        colorization: 1.0
        brightness: 1.0
        colorizationColor: root.tint
    }
}
