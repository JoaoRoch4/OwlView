// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtMultimedia
import Config
import io.qt.filenameprovider

// A file's thumbnail with the Image Board Helper's scene preview: while a
// finger holds it, it shows the scenes ScenePreview (C++) steps through, with
// a bar for the place in the video and the time. Lifting the finger brings
// the thumbnail back. In Play mode (ScenePreview.playing) the video itself
// plays there instead, muted: MediaCodec decodes it and its frames go to the
// scene graph as textures (OpenGL ES), with no copy through the CPU.
Rectangle {
    id: root

    required property url source
    // The thumbnail; empty while there is none.
    required property url thumbnail
    // None: no scenes (the downloads).
    property ScenePreview preview: null
    // Shown while there is no thumbnail, at iconSize, half see-through.
    property url icon
    property int iconSize: 48
    // Only a video has scenes; the others leave the hold to their row.
    property bool previewEnabled: true
    // What covers the frame's bottom (a tile's name bar): the preview's
    // progress line goes right above it, or it would be hidden there.
    property real barInset: 0
    // How the thumbnail fills the frame: cropped (the drawers' frames have
    // its shape already), or whole inside it (a list line's 64 × 40).
    property int fillMode: Image.PreserveAspectCrop
    readonly property bool previewing: preview !== null && preview.source.toString() !== ""
                                       && preview.source.toString() === source.toString()

    // The picture is on show (the icon stands in until then, and for good
    // when there is none).
    readonly property bool ready: picture.status === Image.Ready
    // The level of ThumbService's pages that covers the frame's pixels: few
    // sizes, so QML's pixmap cache keeps one picture per level, not one per
    // frame width. A frame whose width follows the picture sets it from its
    // own size, or the two would chase each other.
    property int level: root.levelFor(Math.max(width, height))

    function levelFor(side: real): int {
        const pixels = side * Screen.devicePixelRatio
        return pixels <= 128 ? 128 : pixels <= 256 ? 256 : 640
    }

    color: Config.frameColor
    clip: true

    Image {
        id: picture

        anchors.fill: parent
        source: root.thumbnail
        sourceSize.width: root.level
        sourceSize.height: root.level
        fillMode: root.fillMode
        asynchronous: true
        visible: status === Image.Ready
    }

    Image {
        anchors.centerIn: parent
        visible: !root.ready
        width: root.iconSize
        height: root.iconSize
        sourceSize.width: root.iconSize
        sourceSize.height: root.iconSize
        opacity: 0.5
        source: root.icon
    }

    readonly property bool playingPreview: root.previewing && root.preview.playing
    // The video playing in the frame while held (Play mode), if any.
    readonly property PlayingPreview played: player.item as PlayingPreview
    // The played preview's place and time (the scenes' come from C++).
    readonly property real shownPosition: playingPreview && played !== null
                                          ? (played.duration > 0 ? played.position / played.duration : 0)
                                          : root.previewing ? root.preview.position : 0
    readonly property string shownTime: playingPreview && played !== null
                                        ? (played.duration > 0
                                           ? root.clock(played.position) + " / " + root.clock(played.duration)
                                           : "")
                                        : root.previewing ? root.preview.time : ""

    // The video itself, muted (no audio output: nothing is heard).
    component PlayingPreview: Item {
        property alias source: media.source
        readonly property real position: media.position
        readonly property real duration: media.duration

        MediaPlayer {
            id: media

            videoOutput: output
            loops: MediaPlayer.Infinite
            Component.onCompleted: play()
        }

        VideoOutput {
            id: output

            anchors.fill: parent
            fillMode: VideoOutput.PreserveAspectCrop
        }
    }

    Component {
        id: playingPreview

        PlayingPreview {
            source: root.source
        }
    }

    // Only while held: the player and its decoder go with the finger.
    Loader {
        id: player

        anchors.fill: parent
        active: root.playingPreview
        sourceComponent: playingPreview
    }

    // Two digits at least: 7 -> "07".
    function pad(n: int): string {
        return (n < 10 ? "0" : "") + n
    }

    function clock(ms: real): string {
        const seconds = Math.floor(ms / 1000)
        return root.pad(Math.floor(seconds / 60)) + ":" + root.pad(seconds % 60)
    }

    Image {
        anchors.fill: parent
        // Small JPEGs from the disk: loaded at once, so no blank between scenes.
        source: root.previewing && !root.preview.playing ? root.preview.frame : ""
        fillMode: Image.PreserveAspectCrop
        visible: root.previewing && status === Image.Ready
    }

    Rectangle {
        visible: root.previewing
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.barInset
        width: parent.width * root.shownPosition
        height: 3
        color: Config.highlightColor
    }

    Rectangle {
        visible: root.previewing && timeLabel.text !== ""
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 4
        width: timeLabel.implicitWidth + 8
        height: timeLabel.implicitHeight + 2
        radius: 3
        color: Qt.rgba(0, 0, 0, 0.7)

        Label {
            id: timeLabel

            Accessible.ignored: true
            anchors.centerIn: parent
            text: root.shownTime
            color: "white"
            font.pixelSize: 11
        }
    }

    TapHandler {
        enabled: root.previewEnabled && root.preview !== null
        // A still finger for 200 ms, as the Image Board Helper's HOLD_MS.
        longPressThreshold: 0.2
        onLongPressed: root.preview.start(root.source)
        onPressedChanged: {
            if (!pressed && root.previewing) {
                root.preview.stop()
            }
        }
        onCanceled: {
            if (root.previewing) {
                root.preview.stop()
            }
        }
    }

    // A frame the list drops mid-hold (a drawer closing) gives the preview,
    // and with it ThumbService's decoder, back.
    Component.onDestruction: {
        if (root.previewing) {
            root.preview.stop()
        }
    }
}
