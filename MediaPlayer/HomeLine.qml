// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// A medium on the home screen as a line (the List view, as the drawers'
// MediaLine): a 64 × 36 picture, the name and the line under it, the chip
// (its length, else the file type) at the end, the progress line of one left
// in the middle under the picture.
Item {
    id: root

    required property homeItem item

    readonly property real aspect: item.aspect > 0 ? item.aspect : 16 / 9

    signal tapped()
    // Held for Preferences.holdSeconds: the item menu (as in the drawers).
    signal held(real x, real y)

    implicitHeight: 52
    Accessible.role: Accessible.Button
    Accessible.name: item.name

    Rectangle {
        id: frame

        anchors.verticalCenter: parent.verticalCenter
        width: 64
        height: 36
        radius: 4
        color: Config.frameColor
        clip: true
        opacity: tap.pressed ? 0.7 : 1

        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(frame.width, frame.height * root.aspect)
            height: frame.height
            source: root.item.thumbnail
            sourceSize.width: ThumbLevel.forPixels(frame.width * Screen.devicePixelRatio)
            sourceSize.height: sourceSize.width
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            visible: status === Image.Ready
        }

        Rectangle {
            visible: root.item.progress >= 0
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            width: parent.width * Math.max(0, root.item.progress)
            height: 2
            color: Config.highlightColor
        }
    }

    Column {
        anchors.left: frame.right
        anchors.leftMargin: 12
        anchors.right: chip.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Label {
            width: parent.width
            text: root.item.name
            color: "white"
            font.pixelSize: 14
            elide: Text.ElideRight
        }

        Label {
            width: parent.width
            text: root.item.subtitle
            color: Config.secondaryTextColor
            font.pixelSize: 12
            elide: Text.ElideRight
        }
    }

    Label {
        id: chip

        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        text: root.item.chip
        color: Config.secondaryTextColor
        font.pixelSize: 12
    }

    TapHandler {
        id: tap

        longPressThreshold: Preferences.holdSeconds
        onTapped: root.tapped()
        onLongPressed: root.held(tap.point.pressPosition.x, tap.point.pressPosition.y)
    }
}
