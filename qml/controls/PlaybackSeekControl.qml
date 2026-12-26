// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import QtMultimedia
import Config
import io.qt.filenameprovider

// The position in the media, in two layouts (the 2026-10-18 redesign). Wide
// (landscape): one row, time, slider, duration. Narrow (portrait, compact):
// the slider across the whole width, the times under it. Info and full screen
// are in the playback bar in both. Nothing to seek (a picture on show, the
// user's request, 2026-10-25): neither, and no height.
Item {
    id: root
    implicitHeight: root.seekable ? (compact ? 56 : 44) : 0

    required property MediaPlayer mediaPlayer
    // The narrow layout.
    property bool compact: false
    // False while a picture shows: the bar and its times go.
    property bool seekable: true
    readonly property bool isMediaSliderPressed: wideSlider.pressed || narrowSlider.pressed
    property alias showSeeker: showSeekerAnim
    property alias hideSeeker: hideSeekerAnim
    // How far a video from the web came, 0 to 1; 0 for a file.
    property real reach: 0
    // The frame under the finger while it drags (SeekPreview, in C++); empty
    // while there is none.
    property url previewFrame
    // The slider being dragged; null when none.
    readonly property CustomSlider draggedSlider: wideSlider.pressed ? wideSlider
                                                 : narrowSlider.pressed ? narrowSlider : null

    // The finger is at ms: the preview may show that frame.
    signal previewRequested(int ms)
    // The drag ended.
    signal previewEnded()

    // Where the media is, for the times and the sliders. It holds while the
    // bar isn't seen (hidden, faded out, under Home): the player's position
    // changes dozens of times a second, and each had the whole window drawn
    // again, music playing under Home too (2026-12-22: 8 s of CPU in 4 s).
    readonly property bool seen: root.visible && root.opacity > 0
    property real shownPosition: 0

    Binding on shownPosition {
        when: root.seen
        value: root.mediaPlayer.position
        restoreMode: Binding.RestoreNone
    }

    // "01:02:03". The minutes within the hour: counted whole until
    // 2026-10-25, an hour and two minutes in read 01:62:03. (The app's
    // TimeText.longClock is the same, in a module this one doesn't import.)
    function getTime(time : int) : string {
        const seconds = Math.floor(Math.max(time, 0) / 1000)
        const h = Math.floor(seconds / 3600).toString()
        const m = (Math.floor(seconds / 60) % 60).toString()
        const s = (seconds % 60).toString()
        return `${h.padStart(2,'0')}:${m.padStart(2,'0')}:${s.padStart(2, '0')}`
    }

    // While the finger drags it, it stays under the finger and the preview
    // shows the frame there; the player seeks when it lifts.
    component MediaSlider: CustomSlider {
        id: mediaSlider

        // Out of Android's accessibility tree: its value changes with every
        // position, and each change had Android's main thread wait on Qt's
        // (QtAccessibilityDelegate.populateNode), which with Bitwarden's or
        // any accessibility service on piled up into "not responding" (ANR,
        // 2026-10-18). The same for the times below.
        Accessible.ignored: true
        backgroundColor: Config.highlightColor
        backgroundOpacity: 0.25
        // The user, 2026-12-23: "Azul e roxo e faz deitado tambem".
        fillStart: Config.playedStartColor
        fillMiddle: Config.playedMiddleColor
        fillEnd: Config.playedEndColor
        neon: Config.neon
        reach: root.reach
        enabled: root.mediaPlayer.seekable
        to: 1.0

        // The screen's pixels along the track: the slider moves by whole
        // ones, or a song's bar redrew the window for steps nobody sees.
        readonly property real pixels: Math.max(1, Math.round(mediaSlider.availableWidth
                                                              * Screen.devicePixelRatio))

        Binding on value {
            when: !mediaSlider.pressed
            value: Math.floor(root.shownPosition / root.mediaPlayer.duration * mediaSlider.pixels)
                   / mediaSlider.pixels
            restoreMode: Binding.RestoreNone
        }

        onMoved: root.previewRequested(value * root.mediaPlayer.duration)
        onPressedChanged: {
            if (pressed) {
                root.previewRequested(value * root.mediaPlayer.duration)
                return
            }
            root.mediaPlayer.setPosition(value * root.mediaPlayer.duration)
            root.previewEnded()
        }
        // Dropped mid-drag (the layout swapped on a rotation): the preview
        // ends, and gives ThumbService's decoder back.
        Component.onDestruction: {
            if (pressed) {
                root.previewEnded()
            }
        }
    }

    component TimeLabel: Label {
        Accessible.ignored: true
        // Over the video: white in both themes (ClockText, SmallClockText).
        color: ClockText.color
    }

    RowLayout {
        visible: root.seekable && !root.compact
        anchors.fill: root
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        spacing: 12

        TimeLabel {
            text: root.getTime(root.shownPosition)
            font: ClockText.font
        }

        MediaSlider {
            id: wideSlider
            Layout.fillWidth: true
            padding: 0
        }

        TimeLabel {
            text: root.getTime(root.mediaPlayer.duration)
            font: ClockText.font
        }
    }

    ColumnLayout {
        visible: root.seekable && root.compact
        anchors.fill: root
        spacing: 0

        MediaSlider {
            id: narrowSlider
            Layout.fillWidth: true
            Layout.preferredHeight: 40
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12

            TimeLabel {
                text: root.getTime(root.shownPosition)
                font: SmallClockText.font
            }

            Item {
                Layout.fillWidth: true
            }

            TimeLabel {
                text: root.getTime(root.mediaPlayer.duration)
                font: SmallClockText.font
            }
        }
    }

    // Above the finger while it drags: the frame there (on Android) and its
    // time.
    Rectangle {
        id: bubble

        // Item.mapToItem is a method, which Qt 6.12 never treats as final:
        // its point can't be read in compiled code, so this one is left to
        // the interpreter.
        readonly property real handleX: root.draggedSlider
                                        ? root.draggedSlider.mapToItem(root, root.draggedSlider.handle.x
                                                                       + root.draggedSlider.handle.width / 2, 0).x // qmllint disable compiler
                                        : 0

        // 16:9, 256 dp across (160 until 2026-10-25, the user found it
        // small), less on a narrower window; SeekPreview grabs at 512 px.
        readonly property real frameWidth: Math.min(256, root.width - 16)

        visible: root.draggedSlider !== null
        z: 2
        width: frameWidth + 8
        height: frameImage.visible ? frameImage.height + 4 + timeLabel.height + 12 : timeLabel.height + 12
        x: Math.max(0, Math.min(root.width - width, handleX - width / 2))
        y: -height - 8
        radius: 8
        color: Qt.rgba(0, 0, 0, 0.8)

        ThumbBlur {
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.topMargin: 4
            width: bubble.frameWidth
            height: Math.round(bubble.frameWidth * 9 / 16)

            Image {
                id: frameImage

                objectName: "seekFrame"
                anchors.fill: parent
                source: root.previewFrame
                cache: false
                fillMode: Image.PreserveAspectFit
                visible: root.previewFrame.toString() !== "" && status === Image.Ready
            }
        }

        Label {
            id: timeLabel

            Accessible.ignored: true
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: 6
            text: root.draggedSlider ? root.getTime(root.draggedSlider.value * root.mediaPlayer.duration) : ""
            color: ClockText.color
            font: ClockText.font
        }
    }

    ParallelAnimation {
        id: hideSeekerAnim
        NumberAnimation {
            target: root
            properties: "opacity"
            to: 0
            duration: Config.controlsExitDuration
            easing: Config.controlsExitCurve
        }
        NumberAnimation {
            target: root
            properties: "anchors.bottomMargin"
            to: -root.height
            duration: Config.controlsExitDuration
            easing: Config.controlsExitCurve
        }
    }

    ParallelAnimation {
        id: showSeekerAnim
        PropertyAnimation {
            target: root
            properties: "opacity"
            to: 1
            duration: Config.controlsDuration
            easing: Config.controlsEnterCurve
        }
        PropertyAnimation {
            target: root
            properties: "anchors.bottomMargin"
            to: 0
            duration: Config.controlsSettleDuration
            easing: Config.controlsEnterCurve
        }
    }
}
