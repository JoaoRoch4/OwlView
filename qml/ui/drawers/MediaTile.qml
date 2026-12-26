// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// One item of a drawer (the playlist's, the file browser's) as a frame at its
// picture's shape, sized by TileLayout: its file type in the corner, the
// length under it, and a dark bar with the name and one button (✕ removes,
// + adds). In the feed (one across, portrait) the picture is centered in a
// frame as wide as the list; in the rows the frame is the picture. The
// current one is ringed.
//
// A tap passes on (tapped, or actionClicked on the button). A hold on the
// picture of a video previews its scenes (SceneThumbnail); a hold on the bar,
// or on any other picture, asks for the item menu (held).
Item {
    id: root

    property bool feed: false
    // Its name on the bar (off in the Square view: equal cropped squares,
    // no title, 2026-12-15); the button and the playing bars stay.
    property bool titled: true
    property url mediaSource
    property url thumbnailUrl
    property real shape: 0
    property ScenePreview preview: null
    property bool previewable: false
    property url icon
    // Its extension, on the icon of a file with no picture only (the user,
    // 2026-12-23: "tira o nome da extensão do app na thumb").
    property string fileType
    // "04:12", shown after a play icon; empty: none.
    property string durationText
    // Room for the length (TileLayout's showDuration).
    property bool roomForDuration: true
    property string label
    property bool current: false
    // The button's icon (icons/<name>.svg): "x", "plus" or "check"; empty
    // for no button.
    property string actionIcon
    // Not a file on the phone (a link): the history marks it with a globe.
    property bool online: false

    // Has the square that ticks it (Selection): the file browser's.
    property bool pickable: false

    readonly property int barHeight: feed ? 40 : 34
    readonly property int actionWidth: feed ? 36 : 32

    signal tapped()
    signal held(real x, real y)
    signal actionClicked()

    clip: true

    function inAction(x: real, y: real): bool {
        return actionIcon !== "" && y >= height - barHeight
               && x >= width - actionWidth
    }

    Rectangle {
        anchors.fill: parent
        color: root.feed && picture.ready ? "transparent" : Config.frameColor
    }

    SceneThumbnail {
        id: picture

        readonly property real pictureShape: root.shape > 0 ? root.shape : 16 / 9

        // The feed's frame is as wide as the list: the picture keeps its own
        // shape in the middle (its height is capped for tall ones).
        width: root.feed && picture.ready
               ? Math.min(root.width, Math.round(root.height * pictureShape)) : root.width
        height: root.height
        level: picture.levelFor(Math.max(root.width, root.height))
        anchors.horizontalCenter: parent.horizontalCenter
        color: "transparent"
        source: root.mediaSource
        thumbnail: root.thumbnailUrl
        preview: root.preview
        previewEnabled: root.previewable && !root.pressOnPick
        icon: root.icon
        iconSize: root.feed ? 72 : 52
        extension: root.fileType
        barInset: root.barHeight
    }

    PickBox {
        id: pick

        source: root.mediaSource
        visible: root.pickable
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 6
    }

    KindBadge {
        extension: root.fileType
        visible: shows !== "" && !root.online
        anchors.left: pick.visible ? pick.right : parent.left
        anchors.top: parent.top
        anchors.topMargin: 6 + (pick.height - height) / 2
        anchors.leftMargin: pick.visible ? 6 : root.feed ? 10 : 8
    }

    // A link, in the history: the corner opposite the length's.
    Rectangle {
        objectName: "onlineBadge"
        visible: root.online
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.topMargin: 6
        anchors.leftMargin: root.feed ? 10 : 8
        width: onlineIcon.width + 8
        height: onlineIcon.height + 6
        radius: 3
        color: Config.overlayColor

        // On the overlay, dark in both themes: the SVG's white.
        Icon {
            id: onlineIcon

            anchors.centerIn: parent
            source: "../icons/globe.svg"
            size: root.feed ? 13 : 11
            tint: "transparent"
        }
    }

    Rectangle {
        visible: root.roomForDuration && root.durationText !== ""
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 6
        anchors.rightMargin: root.feed ? 10 : 8
        width: duration.implicitWidth + 8
        height: duration.implicitHeight + 2
        radius: 3
        color: Config.overlayColor

        Row {
            id: duration

            anchors.centerIn: parent
            spacing: 3

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                source: "../icons/play.svg"
                size: 9
                tint: "transparent"
            }

            Label {
                text: root.durationText
                color: DurationText.color
                font: DurationText.font
            }
        }
    }

    Rectangle {
        visible: root.titled || root.current || root.actionIcon !== ""
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: root.barHeight
        color: Config.overlayColor

        // Feed: bars | name, centered | button. Rows: bars and name from the
        // left | button.
        EqualizerBars {
            id: bars

            visible: root.current
            anchors.left: parent.left
            anchors.leftMargin: root.feed ? 10 : 8
            anchors.verticalCenter: parent.verticalCenter
            large: root.feed
        }

        // On the overlay, dark in both themes: the dark half's dim text.
        Label {
            objectName: "tileLabel"
            visible: root.titled
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: root.feed ? 32 : root.current ? 8 + bars.width + 6 : 8
            anchors.rightMargin: root.actionIcon !== "" ? root.actionWidth : root.feed ? 32 : 8
            anchors.verticalCenter: parent.verticalCenter
            text: FileNames.shown(root.label)
            color: root.current ? PictureText.color : PictureText.dimColor
            font: root.feed ? PictureText.font : SmallPictureText.font
            horizontalAlignment: root.feed ? Text.AlignHCenter : Text.AlignLeft
            elide: FileNames.elide
        }

        Item {
            objectName: "tileAction"

            // Which one it shows, for the tests.
            readonly property string icon: root.actionIcon

            visible: root.actionIcon !== ""
            anchors.right: parent.right
            width: root.actionWidth
            height: parent.height

            // On the bar, dark in both themes: white.
            Icon {
                anchors.centerIn: parent
                source: root.actionIcon !== "" ? "../icons/" + root.actionIcon + ".svg" : ""
                size: root.actionIcon === "x" ? (root.feed ? 18 : 16) : (root.feed ? 22 : 20)
                tint: "transparent"
            }
        }
    }

    // The current one, ringed (the handoff of 2026-10-23); one ticked too.
    Rectangle {
        visible: root.current || (root.pickable && pick.picked)
        anchors.fill: parent
        color: "transparent"
        border.width: root.pickable && pick.picked ? 3 : 2
        border.color: root.pickable && pick.picked ? Config.highlightColor : "white"
    }

    // A scene preview shown during this press: its release isn't a tap.
    property bool previewed: false

    Connections {
        target: picture

        function onPreviewingChanged() {
            if (picture.previewing)
                root.previewed = true
        }
    }

    // A finger on the square never starts the preview.
    readonly property bool pressOnPick: tap.pressed && pick.pressed(root, tap.point.pressPosition.x,
                                                                    tap.point.pressPosition.y)

    TapHandler {
        id: tap

        longPressThreshold: Preferences.holdSeconds
        onPressedChanged: {
            if (pressed)
                root.previewed = false
        }
        onTapped: (eventPoint) => {
            if (root.previewed)
                return
            if (root.inAction(eventPoint.position.x, eventPoint.position.y))
                root.actionClicked()
            else if (root.pickable && (Selection.active
                                       || pick.pressed(root, eventPoint.position.x, eventPoint.position.y)))
                Selection.toggle(root.mediaSource)
            else
                root.tapped()
        }
        onLongPressed: {
            const x = point.pressPosition.x
            const y = point.pressPosition.y
            if (root.inAction(x, y) || pick.pressed(root, x, y))
                return
            const onBar = y >= root.height - root.barHeight
            // On a video's picture the hold shows its scenes.
            if (!onBar && root.previewable && picture.contains(picture.mapFromItem(root, x, y)))
                return
            root.held(x, y)
        }
    }
}
