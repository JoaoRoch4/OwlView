// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia
import Config

// The playback buttons, in two layouts. Wide (landscape: a wide video in full
// screen) is the demo's: rate, shuffle, the transport, loop, a volume slider.
// Narrow (portrait) fits a phone's 360 dp: ☰, rate, the transport, then a
// volume button (a vertical slider pops up), settings and full screen, which
// the seek bar holds in the wide layout, and the playlist.
Item {
    id: root

    implicitHeight: 100

    required property MediaPlayer mediaPlayer
    // The narrow layout.
    property bool compact: false
    readonly property int mediaPlayerState: root.mediaPlayer.playbackState
    property bool isPlaylistShuffled: false
    property bool isPlaylistLooped: false
    property bool isPlaylistVisible: false
    property url playlistIcon: !root.isPlaylistVisible ? ControlImages.iconSource("Playlist_Icon") : ControlImages.iconSource("Playlist_Active", false)
    property url shuffleIcon: !root.isPlaylistShuffled ? ControlImages.iconSource("Shuffle_Icon") : ControlImages.iconSource("Shuffle_Active", false)

    // From 0 to 1; both volume sliders show and set it.
    property real volume: 1
    property alias playbackRate: rate.playbackRate
    property alias playlistButton: playlistButton
    property alias menuButton: menuButton
    // The narrow layout's own; the seek bar has them in the wide one.
    property alias settingsButton: settingsButton
    property alias fullScreenButton: fullScreenButton

    signal playNextFile()
    signal playPreviousFile()

    function changeLoopMode() {
        if (root.mediaPlayer.loops === 1 && !root.isPlaylistLooped) {
            root.mediaPlayer.loops = MediaPlayer.Infinite
        } else if (root.mediaPlayer.loops === MediaPlayer.Infinite) {
            root.mediaPlayer.loops = 1
            root.isPlaylistLooped = true
        } else {
            root.mediaPlayer.loops = 1
            root.isPlaylistLooped = false
        }
    }

    RowLayout {
        id: playerButtons
        anchors.fill: parent
        anchors.leftMargin: root.compact ? 4 : 0
        anchors.rightMargin: root.compact ? 4 : 0
        spacing: root.compact ? 0 : 5

        Item {
            visible: Config.isMobileTarget || !root.compact
            Layout.fillWidth: true
            Layout.preferredWidth: root.compact ? menuButton.implicitWidth : -1
            Layout.minimumWidth: root.compact ? menuButton.implicitWidth : 40
            Layout.maximumWidth: 95

            CustomButton {
                id: menuButton
                icon.source: ControlImages.iconSource("Menu_Icon")
                visible: Config.isMobileTarget
                anchors.centerIn: parent
            }
        }

        PlaybackRateControl {
            id: rate
            Layout.alignment: Qt.AlignVCenter
        }

        Item {
            visible: !root.compact
            Layout.fillWidth: true
        }

        // In the narrow layout every button gets an equal share of the width,
        // so the row fits 360 dp and each is as easy to hit as it can be.
        RowLayout {
            id: controlButtons
            spacing: root.compact ? 0 : 25

            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: root.compact

            CustomButton {
                id: shuffleButton
                icon.source: root.shuffleIcon
                visible: !root.compact
                onClicked: root.isPlaylistShuffled = !root.isPlaylistShuffled
            }

            CustomButton {
                id: previousButton
                Layout.fillWidth: root.compact
                icon.source: ControlImages.iconSource("Previous_Icon")
                onClicked: root.playPreviousFile()
            }

            CustomButton {
                id: playButton
                Layout.fillWidth: root.compact
                icon.source: ControlImages.iconSource("Play_Icon", false)
                onClicked: root.mediaPlayer.play()
            }

            CustomButton {
                id: pausedButton
                Layout.fillWidth: root.compact
                icon.source: ControlImages.iconSource("Stop_Icon", false)
                onClicked: root.mediaPlayer.pause()
            }

            CustomButton {
                id: nextButton
                Layout.fillWidth: root.compact
                icon.source: ControlImages.iconSource("Next_Icon")
                onClicked: root.playNextFile()
            }

            CustomButton {
                id: loopButton
                icon.source: ControlImages.iconSource("Loop_Icon")
                visible: !root.compact
                onClicked: root.changeLoopMode()

                states: [
                    State {
                        name: "noActiveLooping"
                        when: root.mediaPlayer.loops === 1 && !root.isPlaylistLooped
                        PropertyChanges {
                            loopButton.icon.source: ControlImages.iconSource("Loop_Icon")
                        }
                    },
                    State {
                        name: "singleLoop"
                        when: root.mediaPlayer.loops === MediaPlayer.Infinite
                        PropertyChanges {
                            loopButton.icon.source: ControlImages.iconSource("Single_Loop", false)
                        }
                    },
                    State {
                        name: "playlistLoop"
                        when: root.isPlaylistLooped
                        PropertyChanges {
                            loopButton.icon.source: ControlImages.iconSource("Loop_Playlist", false)
                        }
                    }
                ]
            }
        }

        Item {
            visible: !root.compact
            Layout.fillWidth: true
        }

        AudioControl {
            id: audio
            visible: !root.compact
            Layout.fillHeight: true
            Layout.fillWidth: true
            volume: root.volume
            onVolumeEdited: (volume) => root.volume = volume
        }

        // The narrow layout's volume: a button, its slider pops up above it.
        CustomButton {
            id: volumeButton
            visible: root.compact
            Layout.fillWidth: true
            icon.source: ControlImages.iconSource("Volume_Icon")
            onClicked: volumePopup.open()

            Popup {
                id: volumePopup

                x: (volumeButton.width - width) / 2
                y: -height - 8
                width: 56
                height: 200
                padding: 8

                background: Rectangle {
                    color: Qt.rgba(0.07, 0.07, 0.09, 0.95)
                    radius: 12
                }

                CustomSlider {
                    anchors.fill: parent
                    orientation: Qt.Vertical
                    to: 100.0
                    value: root.volume * 100
                    onMoved: {
                        root.volume = value / 100
                        // Dragging broke the binding: back to following it.
                        value = Qt.binding(() => root.volume * 100)
                    }
                }
            }
        }

        CustomButton {
            id: settingsButton
            visible: root.compact
            Layout.fillWidth: true
            icon.source: ControlImages.iconSource("Settings_Icon")
        }

        CustomButton {
            id: fullScreenButton
            visible: root.compact
            Layout.fillWidth: true
            icon.source: ControlImages.iconSource("FullScreen_Icon")
        }

        Item {
            Layout.fillWidth: true
            Layout.preferredWidth: root.compact ? playlistButton.implicitWidth : -1
            Layout.minimumWidth: root.compact ? playlistButton.implicitWidth : 40
            Layout.maximumWidth: 95

            CustomButton {
                id: playlistButton
                anchors.centerIn: parent
                icon.source: root.playlistIcon
            }
        }
    }

    states: [
        State {
            name: "playing"
            when: root.mediaPlayerState == MediaPlayer.PlayingState

            PropertyChanges {
                playButton.visible: false
            }
            PropertyChanges {
                pausedButton.visible: true
            }
        },
        State {
            name: "paused"
            when: root.mediaPlayerState == MediaPlayer.PausedState || root.mediaPlayerState == MediaPlayer.StoppedState

            PropertyChanges {
                playButton.visible: true
            }
            PropertyChanges {
                pausedButton.visible: false
            }
        }
    ]
}
