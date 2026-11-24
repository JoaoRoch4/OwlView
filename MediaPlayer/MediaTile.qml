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
    property url mediaSource
    property url thumbnailUrl
    property real shape: 0
    property ScenePreview preview: null
    property bool previewable: false
    property url icon
    property string fileType
    // "▶ 04:12" without the arrow; empty: none.
    property string durationText
    // Room for the length (TileLayout's showDuration).
    property bool roomForDuration: true
    property string label
    property bool current: false
    // "✕", "+" or "✓"; empty for no button.
    property string actionText
    // Not a file on the phone (a link): the history marks it 🌐.
    property bool online: false

    readonly property int barHeight: feed ? 40 : 34
    readonly property int actionWidth: feed ? 36 : 32

    signal tapped()
    signal held(real x, real y)
    signal actionClicked()

    clip: true

    function inAction(x: real, y: real): bool {
        return actionText !== "" && y >= height - barHeight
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
        previewEnabled: root.previewable
        icon: root.icon
        iconSize: root.feed ? 48 : 32
        barInset: root.barHeight
    }

    ExtBadge {
        id: badge

        visible: root.fileType !== ""
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 6
        anchors.rightMargin: root.feed ? 10 : 8
        large: root.feed
        text: root.fileType
    }

    // A link, in the history: the corner opposite the extension's.
    Rectangle {
        objectName: "onlineBadge"
        visible: root.online
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.topMargin: 6
        anchors.leftMargin: root.feed ? 10 : 8
        width: onlineLabel.implicitWidth + 8
        height: onlineLabel.implicitHeight + 2
        radius: 3
        color: Config.overlayColor

        Label {
            id: onlineLabel

            anchors.centerIn: parent
            text: "🌐"
            font.pixelSize: root.feed ? 13 : 11
        }
    }

    Rectangle {
        visible: root.roomForDuration && root.durationText !== ""
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: root.feed ? 46 : 36
        anchors.rightMargin: root.feed ? 10 : 8
        width: durationLabel.implicitWidth + 8
        height: durationLabel.implicitHeight + 2
        radius: 3
        color: Config.overlayColor

        Label {
            id: durationLabel

            anchors.centerIn: parent
            text: "▶ " + root.durationText
            color: "white"
            font.pixelSize: 11
        }
    }

    Rectangle {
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
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: root.feed ? 32 : root.current ? 8 + bars.width + 6 : 8
            anchors.rightMargin: root.actionText !== "" ? root.actionWidth : root.feed ? 32 : 8
            anchors.verticalCenter: parent.verticalCenter
            text: root.label
            color: root.current ? "white" : Colors.dark(Colors.DimTextColor)
            font.pixelSize: root.feed ? 15 : 13
            horizontalAlignment: root.feed ? Text.AlignHCenter : Text.AlignLeft
            elide: Text.ElideRight
        }

        Label {
            objectName: "tileAction"
            visible: root.actionText !== ""
            anchors.right: parent.right
            width: root.actionWidth
            height: parent.height
            text: root.actionText
            color: "white"
            font.pixelSize: root.actionText === "✕" ? (root.feed ? 16 : 14)
                                                    : (root.feed ? 22 : 20)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    // The current one, ringed (the handoff of 2026-10-23).
    Rectangle {
        visible: root.current
        anchors.fill: parent
        color: "transparent"
        border.width: 2
        border.color: "white"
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

    TapHandler {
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
            else
                root.tapped()
        }
        onLongPressed: {
            const x = point.pressPosition.x
            const y = point.pressPosition.y
            if (root.inAction(x, y))
                return
            const onBar = y >= root.height - root.barHeight
            // On a video's picture the hold shows its scenes.
            if (!onBar && root.previewable && picture.contains(picture.mapFromItem(root, x, y)))
                return
            root.held(x, y)
        }
    }
}
