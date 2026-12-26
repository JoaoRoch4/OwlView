// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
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

    // Its shadow, as every tile's (ShadowTile: how high, C++).
    readonly property ShadowTile cast: ShadowTile {}
    required property homeItem item
    property bool showName: false
    // Bare (HomeFeed.bare, the eye): only the picture, nothing over it.
    property bool bare: false
    // The one-column feed (the user, 2026-12-15: "uma coluna tem que ser a
    // imagem original"): an image shows its file at full resolution over
    // the thumbnail once it came; a video keeps its thumbnail.
    property bool original: false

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
        return !root.bare && x >= root.width - menu.touchSize && y <= menu.touchSize
    }

    // A finger on the ⋮ or on the square never starts the preview.
    readonly property bool pressOnMenu: tap.pressed
                                        && (root.inMenu(tap.point.pressPosition.x,
                                                        tap.point.pressPosition.y)
                                            || pick.pressed(root, tap.point.pressPosition.x,
                                                            tap.point.pressPosition.y))

    Connections {
        target: picture

        function onPreviewingChanged() {
            if (picture.previewing)
                root.previewed = true
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: root.item.name

    // Lifted off the ground (shadow-tile, 2026-11-20), its shadow away from
    // the lamp, a real one's range (ShadowCast, 2026-11-28).
    ShadowCast {
        anchors.fill: parent
        draw: root.cast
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
            icon: Images.fileIcon(root.item.ext, root.item.kind)
            extension: root.item.ext
            // Its name on the picture's foot, below.
            barInset: root.showName && !root.bare ? 28 : 0
            level: picture.levelFor(Math.max(root.width, root.height))
            preview: root.preview
            previewEnabled: root.previewable && !root.pressOnMenu
        }

        // The three below show the file itself over its thumbnail, sharper or
        // moving. Blurred (ThumbBlur), there is nothing of it to see: only the
        // thumbnail is left, and the file isn't read.

        // Let go a screen away: whole files are many times a thumbnail.
        OnScreenImage {
            id: full

            objectName: "originalPicture"
            anchors.fill: parent
            visible: full.status === Image.Ready
            picture: root.original && root.item.kind === ItemKind.Image && !root.item.longPicture
                     && !Preferences.blurThumbs ? root.item.source : ""
            keep: false
            screensAhead: 1
            fillMode: Image.PreserveAspectFit
            autoTransform: true
            smooth: true
            mipmap: true
        }

        // A comic's strip: its file in strips at the tile's width, over the
        // thumbnail (too narrow, at the long side's level, to be sharp).
        LongPicture {
            anchors.fill: parent
            picture: root.item.longPicture && !Preferences.blurThumbs ? root.item.source : ""
        }

        // A GIF (or an animated WebP or AVIF) moves over its thumbnail while
        // it is on screen, four at most at once (the user, 2026-12-16: "faz
        // o gif rodar na thumbnail"); the thumbnail shows until a frame came.
        AnimatedPicture {
            id: moving

            objectName: "animatedPicture"
            anchors.fill: parent
            crop: true
            source: root.item.kind === ItemKind.Image && !Preferences.blurThumbs
                    ? root.item.source : ""
        }

        // Ticks it (Selection); the ring says so from afar.
        PickBox {
            id: pick

            source: root.item.source
            visible: !root.bare
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 6
        }

        Rectangle {
            anchors.fill: parent
            visible: pick.picked
            color: "transparent"
            border.width: 3
            border.color: Config.highlightColor
        }

        KindBadge {
            id: kindBadge

            extension: root.item.ext
            kind: root.item.kind
            visible: shows !== "" && !root.bare
            anchors.left: pick.right
            anchors.verticalCenter: pick.verticalCenter
            anchors.leftMargin: 6
        }

        NewBadge {
            visible: root.item.isNew && !root.bare
            anchors.left: kindBadge.visible ? kindBadge.right : pick.right
            anchors.top: parent.top
            anchors.margins: 6
        }

        HomeTileMenu {
            id: menu

            visible: !root.bare
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 6
        }

        // The name over the picture's foot, on a shade that keeps it legible
        // on a light picture; left of the chip, over the progress line.
        Rectangle {
            visible: root.showName && !root.bare && root.item.name !== ""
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
                anchors.rightMargin: 8 + (chipBox.visible ? chipBox.width + 4 : 0)
                                     + (resolution.visible ? resolution.width + 6 : 0)
                anchors.bottomMargin: 9
                text: FileNames.shown(root.item.name)
                color: SmallPictureText.color
                font: SmallPictureText.font
                elide: Text.ElideRight
            }
        }

        Rectangle {
            id: chipBox

            objectName: "tileChip"
            visible: root.item.chip !== "" && !root.bare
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
                color: TagText.color
                font: TagText.font
            }
        }

        ResolutionBadge {
            id: resolution

            text: root.item.resolution
            visible: text !== "" && !root.bare
            anchors.right: chipBox.visible ? chipBox.left : parent.right
            anchors.verticalCenter: chipBox.verticalCenter
            anchors.rightMargin: 6
        }

        Rectangle {
            visible: root.item.progress >= 0 && !root.bare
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
            else if (Selection.active || pick.pressed(root, eventPoint.position.x, eventPoint.position.y))
                Selection.toggle(root.item.source)
            else
                root.tapped()
        }
        onLongPressed: {
            if (!root.previewable && !root.pressOnMenu)
                root.held(tap.point.pressPosition.x, tap.point.pressPosition.y)
        }
    }
}
