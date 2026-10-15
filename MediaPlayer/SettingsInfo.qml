// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Fusion
import QtMultimedia
import Config
import io.qt.filenameprovider

// Info, tracks and theme, over the video: translucent and dark like the
// playlist panel, whatever the theme.
Rectangle {
    id: root
    implicitWidth: 380
    color: Qt.rgba(0.07, 0.07, 0.09, 0.72)
    radius: 16

    property alias tracksInfo: tracksInfo
    required property MediaPlayer mediaPlayer
    required property MediaInfo mediaInfo
    required property int selectedAudioTrack
    required property int selectedVideoTrack
    required property int selectedSubtitleTrack

    // The renderer's details exist only once the window has drawn.
    onVisibleChanged: {
        if (visible) {
            mediaInfo.refresh()
        }
    }

    MouseArea {
        anchors.fill: root
        preventStealing: true
    }

    TabBar {
        id: bar
        width: root.width
        contentHeight: 56
        background: null

        Repeater {
            model: [qsTr("Info"), qsTr("Tracks"), qsTr("Theme")]

            TabButton {
                id: tab
                required property int index
                required property string modelData
                readonly property bool current: bar.currentIndex === index

                // The current tab is underlined in green.
                background: Rectangle {
                    color: "transparent"

                    Rectangle {
                        anchors.bottom: parent.bottom
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width - 24
                        height: 3
                        radius: 1.5
                        color: tab.current ? Config.highlightColor : Qt.rgba(1, 1, 1, 0.12)
                    }
                }

                contentItem: Label {
                    verticalAlignment: Text.AlignVCenter
                    horizontalAlignment: Text.AlignHCenter
                    text: tab.modelData
                    font.pixelSize: 18
                    color: tab.current ? Config.highlightColor : "#bbbbbb"
                }
            }
        }
    }

    StackLayout {
        width: root.width
        anchors.top: bar.bottom
        anchors.bottom: root.bottom
        currentIndex: bar.currentIndex

        MetadataInfo {
            sections: root.mediaInfo.sections
        }

        TracksInfo {
            id: tracksInfo
            mediaPlayer: root.mediaPlayer
            selectedAudioTrack: root.selectedAudioTrack
            selectedVideoTrack: root.selectedVideoTrack
            selectedSubtitleTrack: root.selectedSubtitleTrack
        }

        ThemeInfo { id: themeInfo }
    }
}
