// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import Config
import io.qt.filenameprovider

// A medium in the masonry (the Image Board Helper's "whole images"): its
// picture alone, at the tile's shape (MasonryLayout made it the picture's),
// with the chip (its length or file type), NEW and the progress line over
// it; no name under it, as the IBH's feed, unless showName (HomeFeed.names,
// the "i" of 2026-11-18) puts it over the picture's foot: under it would
// change the tile's height, which MasonryLayout gave the picture's shape.
// Rounded as HomeTile: a ring of the screen's color, no mask.
Item {
    id: root

    required property homeItem item
    property bool showName: false

    signal tapped()
    // The item menu (as in the drawers): a tap on the ⋮, or a hold on a tile
    // with no preview (a hold on a video's picture is its preview's).
    signal held(real x, real y)

    // The scenes a hold shows (Main.qml's ScenePreview); none: no preview.
    property ScenePreview preview: null
    readonly property bool previewable: root.preview !== null && root.item.kind === ItemKind.Video
    // A preview shown during this press: its release isn't a tap.
    property bool previewed: false

    // A point of the tile in its ⋮'s corner.
    function inMenu(x: real, y: real): bool {
        return x >= root.width - menu.touchSize && y <= menu.touchSize
    }

    // A finger on the ⋮ never starts the preview.
    readonly property bool pressOnMenu: tap.pressed
                                        && root.inMenu(tap.point.pressPosition.x,
                                                       tap.point.pressPosition.y)

    Connections {
        target: picture

        function onPreviewingChanged() {
            if (picture.previewing)
                root.previewed = true
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: root.item.name

    // Lifted off the ground, its shadow away from the light (shadow-tile,
    // 2026-11-20).
    RectangularShadow {
        anchors.fill: parent
        offset.x: 4
        offset.y: 3
        blur: 10
        color: Qt.rgba(Config.shadowColor.r, Config.shadowColor.g, Config.shadowColor.b,
                       Config.shadowStrength)
    }

    Rectangle {
        anchors.fill: parent
        color: Config.frameColor
        opacity: tap.pressed && !picture.previewing ? 0.7 : 1

        // Held, a video previews its scenes (or plays muted) here.
        SceneThumbnail {
            id: picture

            anchors.fill: parent
            color: "transparent"
            source: root.item.source
            thumbnail: root.item.thumbnail
            level: picture.levelFor(Math.max(root.width, root.height))
            preview: root.preview
            previewEnabled: root.previewable && !root.pressOnMenu
        }

        NewBadge {
            visible: root.item.isNew
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 6
        }

        HomeTileMenu {
            id: menu

            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 6
        }

        // The name over the picture's foot, on a shade that keeps it legible
        // on a light picture; left of the chip, over the progress line.
        Rectangle {
            visible: root.showName && root.item.name !== ""
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 40
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0.7) }
            }

            Label {
                objectName: "tileName"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.leftMargin: 8
                anchors.rightMargin: chipBox.visible ? chipBox.width + 12 : 8
                anchors.bottomMargin: 9
                text: root.item.name
                color: "white"
                font.pixelSize: 13
                elide: Text.ElideRight
            }
        }

        Rectangle {
            id: chipBox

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

        longPressThreshold: Preferences.holdSeconds
        onPressedChanged: {
            if (tap.pressed)
                root.previewed = false
        }
        onTapped: (eventPoint) => {
            if (root.previewed)
                return
            if (root.inMenu(eventPoint.position.x, eventPoint.position.y))
                root.held(root.width - menu.touchSize / 2, menu.touchSize / 2)
            else
                root.tapped()
        }
        onLongPressed: {
            if (!root.previewable)
                root.held(tap.point.pressPosition.x, tap.point.pressPosition.y)
        }
    }
}
