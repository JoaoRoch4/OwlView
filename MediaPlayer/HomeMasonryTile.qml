// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// A medium in the masonry (the Image Board Helper's "whole images"): its
// picture alone, at the tile's shape (MasonryLayout made it the picture's),
// with the chip (its length or file type), NEW and the progress line over
// it; no name under it, as the IBH's feed. Rounded as HomeTile: a ring of
// the screen's color, no mask.
Item {
    id: root

    required property homeItem item

    signal tapped()

    Accessible.role: Accessible.Button
    Accessible.name: root.item.name

    Rectangle {
        anchors.fill: parent
        color: Config.frameColor
        opacity: tap.pressed ? 0.7 : 1

        Image {
            // ThumbService's pages: few sizes, one picture per level.
            readonly property real pixels: Math.max(root.width, root.height)
                                           * Screen.devicePixelRatio
            readonly property int level: ThumbLevel.forPixels(pixels)

            anchors.fill: parent
            source: root.item.thumbnail
            sourceSize.width: level
            sourceSize.height: level
            // Whole when the shape was known; a strip too tall is cropped.
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            visible: status === Image.Ready
        }

        NewBadge {
            visible: root.item.isNew
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 6
        }

        Rectangle {
            visible: root.item.chip !== ""
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.rightMargin: 6
            anchors.bottomMargin: 8
            width: chip.implicitWidth + 12
            height: 20
            radius: 3
            color: Config.overlayColor

            Label {
                id: chip

                anchors.centerIn: parent
                text: root.item.chip
                color: "white"
                font.pixelSize: 12
                font.weight: Font.Medium
            }
        }

        Rectangle {
            visible: root.item.progress >= 0
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 3
            color: Qt.rgba(158 / 255, 158 / 255, 158 / 255, 0.35)

            Rectangle {
                width: parent.width * Math.max(0, root.item.progress)
                height: parent.height
                color: Config.highlightColor
            }
        }
    }

    // The rounded corners: its inner edge is the picture's, 6 dp round.
    Rectangle {
        x: -3
        y: -3
        width: root.width + 6
        height: root.height + 6
        radius: 9
        color: "transparent"
        border.width: 3
        border.color: Config.mainColor
    }

    TapHandler {
        id: tap

        onTapped: root.tapped()
    }
}
