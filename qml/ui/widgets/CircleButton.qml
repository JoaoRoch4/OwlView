// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

// A round icon button: a 44 dp circle with a 22 dp icon (the home screen's
// back and search), lit while pressed, or while its panel is open (active).
AbstractButton {
    id: control

    property url source
    property int iconSize: 22
    property bool active: false
    // The icon's color (Icon's): the theme's by default; transparent over
    // the player (TopCorner), white in both themes.
    property color tint: Config.iconTint

    implicitWidth: 44
    implicitHeight: 44

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            size: control.iconSize
            source: control.source
            tint: control.tint
        }
    }

    background: Rectangle {
        radius: width / 2
        color: control.down ? Config.pressedColor
             : control.active ? Config.activeColor : "transparent"
    }
}
