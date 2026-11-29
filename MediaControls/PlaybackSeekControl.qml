// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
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
        enabled: root.mediaPlayer.seekable
        to: 1.0

        Binding on value {
            when: !mediaSlider.pressed
            value: root.mediaPlayer.position / root.mediaPlayer.duration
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
            text: root.getTime(root.mediaPlayer.position)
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
                text: root.getTime(root.mediaPlayer.position)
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

        Image {
            id: frameImage

            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.topMargin: 4
            width: bubble.frameWidth
            height: Math.round(bubble.frameWidth * 9 / 16)
            source: root.previewFrame
            fillMode: Image.PreserveAspectFit
            visible: root.previewFrame.toString() !== "" && status === Image.Ready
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
