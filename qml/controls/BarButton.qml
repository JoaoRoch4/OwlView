// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material

// A playback bar button: its icon at the size the design gives it, centred in
// a cell a finger can hit, and a small white dot under it while its mode is
// on (shuffle, loop).
AbstractButton {
    id: control

    property url source
    property int iconSize: 24
    property bool dot: false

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
        }
    }

    background: Item {
        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width, parent.height)
            height: width
            radius: width / 2
            color: "white"
            opacity: control.down ? 0.12 : 0
        }

        Rectangle {
            visible: control.dot
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 2
            width: 4
            height: 4
            radius: 2
            color: "white"
        }
    }
}
