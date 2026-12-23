// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

// A playback bar button: its icon at the size the design gives it, centred in
// a cell a finger can hit, lit while pressed or while what it switches is on
// (shuffle, loop, the playlist), as the app's round buttons (CircleButton).
// The icons (icons/bar/) are white, or blue and purple: the player is dark in both themes.
AbstractButton {
    id: control

    property url source
    property int iconSize: 24
    property bool active: false

    implicitWidth: 44
    implicitHeight: 44

    contentItem: Item {
        Image {
            anchors.centerIn: parent
            width: control.iconSize
            height: control.iconSize
            sourceSize.width: control.iconSize
            sourceSize.height: control.iconSize
            fillMode: Image.PreserveAspectFit
            source: control.source
            layer.enabled: Config.monochrome
            layer.effect: GreyEffect {}
        }
    }

    background: Item {
        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width, parent.height, 44)
            height: width
            radius: width / 2
            color: control.down ? Config.pressedColor
                 : control.active ? Config.activeColor : "transparent"
        }
    }
}
