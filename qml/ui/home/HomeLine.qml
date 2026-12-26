// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import MediaControls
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
    // The item menu (as in the drawers): a tap on the ⋮ at the end, or a
    // hold of Preferences.holdSeconds.
    signal held(real x, real y)

    // A point of the line on its ⋮.
    function inMenu(x: real): bool {
        return x >= root.width - menu.touchSize
    }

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

        ThumbBlur {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(frame.width, frame.height * root.aspect)
            height: frame.height

            // Asked for only while the line is on screen.
            OnScreenImage {
                id: thumb

                // A square asked for: both sides from one value (height bound to
                // width made a binding loop on sourceSize, in the log of
                // 2026-12-16).
                readonly property int side: ThumbLevel.forPixels(frame.width * Screen.devicePixelRatio)

                anchors.fill: parent
                picture: root.item.thumbnail
                sourceSize: Qt.size(thumb.side, thumb.side)
                fillMode: Image.PreserveAspectCrop
                visible: status === Image.Ready
            }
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

    // Ticks it (Selection), on the picture's corner.
    PickBox {
        id: pick

        source: root.item.source
        anchors.left: frame.left
        anchors.top: frame.top
        anchors.margins: 2
    }

    Column {
        anchors.left: frame.right
        anchors.leftMargin: 12
        anchors.right: chip.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Label {
            objectName: "homeLineName"
            width: parent.width
            text: FileNames.shown(root.item.name)
            color: SmallText.color
            font: SmallText.font
            elide: FileNames.elide
        }

        Label {
            width: parent.width
            text: root.item.subtitle
            color: CaptionText.color
            font: CaptionText.font
            elide: Text.ElideRight
        }
    }

    Label {
        id: chip

        anchors.right: menu.left
        anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        text: root.item.chip
        color: CaptionText.color
        font: CaptionText.font
    }

    HomeTileMenu {
        id: menu

        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        plain: true
    }

    TapHandler {
        id: tap

        longPressThreshold: Preferences.holdSeconds
        onTapped: (eventPoint) => {
            if (root.inMenu(eventPoint.position.x))
                root.held(root.width - menu.touchSize / 2, root.height / 2)
            else if (Selection.active || pick.pressed(root, eventPoint.position.x, eventPoint.position.y))
                Selection.toggle(root.item.source)
            else
                root.tapped()
        }
        onLongPressed: root.held(tap.point.pressPosition.x, tap.point.pressPosition.y)
    }
}
