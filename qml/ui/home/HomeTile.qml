// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// A medium on the home screen (README §0), from one of HomeFeed's maps: its
// picture at 16:9 (a tall one pillarboxed, a wide one cropped), a chip with
// its length or file type, NEW, the progress line of one left in the middle,
// and its name and a line under it. The rounded corners are a ring of the
// screen's color over the square picture: a mask would cost the GPU a pass
// per tile.
Item {
    id: root

    // Its shadow, as every tile's (ShadowTile: how high, C++).
    readonly property ShadowTile cast: ShadowTile {}
    required property homeItem item
    // 13 in the grids of a folder or of the search.
    property int nameSize: 14
    // The Square view (2026-12-15): the picture cropped to a square, no
    // name under it.
    property bool square: false
    // Bare (HomeFeed.bare, the eye): only the picture, nothing over it.
    property bool bare: false

    readonly property real aspect: item.aspect > 0 ? item.aspect : 16 / 9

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

    implicitHeight: root.square ? width : Config.homeTileHeight(width, nameSize)
    Accessible.role: Accessible.Button
    Accessible.name: item.name

    Item {
        anchors.fill: parent
        opacity: tap.pressed && !picture.previewing ? 0.7 : 1

        // Lifted off the ground (shadow-tile, 2026-11-20), its shadow away
        // from the lamp, a real one's range (ShadowCast, 2026-11-28).
        ShadowCast {
            x: frame.x
            y: frame.y
            width: frame.width
            height: frame.height
            radius: frame.radius
            draw: root.cast
        }

        Rectangle {
            id: frame

            width: parent.width
            height: root.square ? width : Math.round(width * 9 / 16)
            color: Config.frameColor

            // Pillarboxed when tall; held, a video previews its scenes (or
            // plays muted) here.
            SceneThumbnail {
                id: picture

                anchors.horizontalCenter: parent.horizontalCenter
                width: root.square ? frame.width : Math.min(frame.width, frame.height * root.aspect)
                height: frame.height
                color: "transparent"
                source: root.item.source
                thumbnail: root.item.thumbnail
                icon: Images.fileIcon(root.item.ext, root.item.kind)
                extension: root.item.ext
                level: picture.levelFor(frame.width)
                preview: root.preview
                previewEnabled: root.previewable && !root.pressOnMenu
            }

            // A GIF moves over its thumbnail, at the thumbnail's place (as
            // the masonry's tile, 2026-12-16); not while thumbnails are
            // blurred (ThumbBlur), which leaves only the thumbnail.
            AnimatedPicture {
                id: moving

                objectName: "animatedPicture"
                anchors.fill: picture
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

        // Under the picture, on the ground: the theme's ink.
        Label {
            id: name

            objectName: "homeTileName"
            visible: !root.square
            anchors.top: frame.bottom
            anchors.topMargin: 6
            width: parent.width
            height: Math.ceil(root.nameSize * 1.172)
            verticalAlignment: Text.AlignVCenter
            text: FileNames.shown(root.item.name)
            color: Config.secondaryColor
            font.pixelSize: root.nameSize
            elide: Text.ElideRight
        }

        Label {
            visible: !root.square
            anchors.top: name.bottom
            anchors.topMargin: 2
            width: parent.width
            height: 15
            verticalAlignment: Text.AlignVCenter
            text: root.item.subtitle
            color: CaptionText.color
            font: CaptionText.font
            elide: Text.ElideRight
        }
    }

    // The rounded corners: its inner edge is the picture's, 6 dp round.
    Rectangle {
        x: -3
        y: -3
        width: frame.width + 6
        height: frame.height + 6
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
