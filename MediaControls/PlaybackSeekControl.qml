// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia
import Config

// The position in the media, in two layouts. Wide (landscape): the demo's one
// row, time, slider, duration, settings and full screen. Narrow (portrait,
// compact): the slider across the whole width, the times under it; the
// playback bar holds settings and full screen.
Item {
    id: root
    implicitHeight: compact ? 56 : 44

    required property MediaPlayer mediaPlayer
    // The narrow layout.
    property bool compact: false
    property alias fullScreenButton: fullScreenButton
    property alias settingsButton: settingsButton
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

    function getTime(time : int) : string {
        const h = Math.floor(time / 3600000).toString()
        const m = Math.floor(time / 60000).toString()
        const s = Math.floor(time / 1000 - m * 60).toString()
        return `${h.padStart(2,'0')}:${m.padStart(2,'0')}:${s.padStart(2, '0')}`
    }

    // While the finger drags it, it stays under the finger and the preview
    // shows the frame there; the player seeks when it lifts.
    component MediaSlider: CustomSlider {
        id: mediaSlider

        backgroundColor: !Config.activeTheme ? "white" : Config.highlightColor
        backgroundOpacity: !Config.activeTheme ? 0.8 : 0.25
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
    }

    component TimeLabel: Label {
        color: Config.secondaryColor
        font.bold: true
    }

    RowLayout {
        visible: !root.compact
        anchors.fill: root
        anchors.leftMargin: 10
        anchors.rightMargin: 10

        TimeLabel {
            text: root.getTime(root.mediaPlayer.position)
        }

        MediaSlider {
            id: wideSlider
            Layout.fillWidth: true
        }

        TimeLabel {
            text: root.getTime(root.mediaPlayer.duration)
        }

        CustomButton {
            id: settingsButton
            icon.source: ControlImages.iconSource("Settings_Icon")
        }

        CustomButton {
            id: fullScreenButton
            icon.source: ControlImages.iconSource("FullScreen_Icon")
        }
    }

    ColumnLayout {
        visible: root.compact
        anchors.fill: root
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 0

        MediaSlider {
            id: narrowSlider
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 6
            Layout.rightMargin: 6

            TimeLabel {
                text: root.getTime(root.mediaPlayer.position)
                font.pixelSize: 13
            }

            Item {
                Layout.fillWidth: true
            }

            TimeLabel {
                text: root.getTime(root.mediaPlayer.duration)
                font.pixelSize: 13
            }
        }
    }

    // Above the finger while it drags: the frame there (on Android) and its
    // time.
    Rectangle {
        id: bubble

        readonly property real handleX: root.draggedSlider
                                        ? root.draggedSlider.mapToItem(root, root.draggedSlider.handle.x
                                                                       + root.draggedSlider.handle.width / 2, 0).x
                                        : 0

        visible: root.draggedSlider !== null
        z: 2
        width: 168
        height: frameImage.visible ? 94 + timeLabel.height + 12 : timeLabel.height + 12
        x: Math.max(0, Math.min(root.width - width, handleX - width / 2))
        y: -height - 8
        radius: 8
        color: Qt.rgba(0, 0, 0, 0.8)

        Image {
            id: frameImage

            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.topMargin: 4
            width: 160
            height: 90
            source: root.previewFrame
            fillMode: Image.PreserveAspectFit
            visible: root.previewFrame.toString() !== "" && status === Image.Ready
        }

        Label {
            id: timeLabel

            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: 6
            text: root.draggedSlider ? root.getTime(root.draggedSlider.value * root.mediaPlayer.duration) : ""
            color: "white"
            font.bold: true
        }
    }

    ParallelAnimation {
        id: hideSeekerAnim
        NumberAnimation {
            target: root
            properties: "opacity"
            to: 0
            duration: 1000
            easing.type: Easing.InOutQuad
        }
        NumberAnimation {
            target: root
            properties: "anchors.bottomMargin"
            to: -root.height
            duration: 1000
            easing.type: Easing.InOutQuad
        }
    }

    ParallelAnimation {
        id: showSeekerAnim
        PropertyAnimation {
            target: root
            properties: "opacity"
            to: 1
            duration: 1000
            easing.type: Easing.InOutQuad
        }
        PropertyAnimation {
            target: root
            properties: "anchors.bottomMargin"
            to: 0
            duration: 500
            easing.type: Easing.InOutQuad
        }
    }
}
