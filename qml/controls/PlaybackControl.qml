// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtMultimedia
import io.qt.filenameprovider

// The playback buttons, with play on the screen's centre line (the 2026-10-18
// redesign). Portrait (compact) has two rows: the transport (shuffle,
// previous, play, next, loop, in five 72 dp columns) and the utilities (☰ for
// the file browser on the left edge, rate, volume, full screen, the playlist
// on the right edge, the sides of their drawers). Landscape has one row: ☰
// and rate on the left, the transport centred, volume, full screen and the
// playlist on the right. Info sits in the top corner since the handoff of
// 2026-10-23 (Main.qml). The buttons only report taps; what
// they change lives in C++ (PlayerSession's loop mode, PlaylistModel's
// shuffle). A picture on show (still) has nothing to play: no play, rate or
// volume.
Item {
    id: root

    required property MediaPlayer mediaPlayer
    // Portrait's two rows.
    property bool compact: false
    readonly property bool playing: root.mediaPlayer.playbackState === MediaPlayer.PlayingState
    property bool shuffle: false
    // PlayerSession.LoopMode: 0 off, 1 the current entry, 2 the playlist.
    property int loopMode: 0
    property bool isPlaylistVisible: false
    // A picture on show: play, the rate and the volume go.
    property bool still: false
    // From 0 to 1; both volume sliders show and set it.
    property real volume: 1
    property int rateIndex: 2
    readonly property real playbackRate: rateLandscape.rates[root.rateIndex]
    // The rates offered (the settings panel lists them too).
    // final: its elements read in compiled code (SettingsPanel).
    final readonly property list<real> rates: rateLandscape.rates
    // A popup of the bar is open (the rates, the volume): the controls stay
    // (README §1).
    readonly property bool popupOpen: ratePortrait.listOpen || rateLandscape.listOpen
                                      || volumePopup.opened

    readonly property url shuffleIcon: root.shuffle ? ControlImages.plainIconSource("Shuffle_Active")
                                                    : ControlImages.darkIconSource("Shuffle_Icon")
    readonly property url loopIcon: root.loopMode === 1 ? ControlImages.plainIconSource("Single_Loop")
                                    : root.loopMode === 2 ? ControlImages.plainIconSource("Loop_Playlist")
                                                          : ControlImages.darkIconSource("Loop_Icon")
    readonly property url playIcon: root.playing ? ControlImages.plainIconSource("Stop_Icon")
                                                 : ControlImages.plainIconSource("Play_Icon")
    readonly property url playlistIcon: root.isPlaylistVisible ? ControlImages.plainIconSource("Playlist_Active")
                                                               : ControlImages.darkIconSource("Playlist_Icon")

    signal playNextFile()
    signal playPreviousFile()
    signal shuffleTapped()
    signal loopTapped()
    signal menuTapped()
    signal fullScreenTapped()
    signal playlistTapped()

    function togglePlay() {
        root.playing ? root.mediaPlayer.pause() : root.mediaPlayer.play()
    }

    implicitHeight: root.compact ? 128 : 72

    // Portrait: the transport, play in the middle column, so on the screen's
    // centre line.
    Row {
        visible: root.compact
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        height: 76

        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: 72
            height: 48
            source: root.shuffleIcon
            iconSize: 26
            dot: root.shuffle
            onClicked: root.shuffleTapped()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: 72
            height: 48
            source: ControlImages.darkIconSource("Previous_Icon")
            onClicked: root.playPreviousFile()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: 72
            height: 64
            visible: !root.still
            source: root.playIcon
            iconSize: 64
            onClicked: root.togglePlay()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: 72
            height: 48
            source: ControlImages.darkIconSource("Next_Icon")
            onClicked: root.playNextFile()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: 72
            height: 48
            source: root.loopIcon
            iconSize: 26
            dot: root.loopMode !== 0
            onClicked: root.loopTapped()
        }
    }

    // Portrait: the utilities, five equal columns.
    Row {
        id: utilities

        // ☰, rate, volume, full screen, playlist; a picture's three.
        readonly property real column: width / (root.still ? 3 : 5)

        visible: root.compact
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 4
        anchors.rightMargin: 4
        height: 52

        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: utilities.column
            source: ControlImages.darkIconSource("Menu_Icon")
            iconSize: 22
            onClicked: root.menuTapped()
        }
        Item {
            visible: !root.still
            width: utilities.column
            height: parent.height

            PlaybackRateControl {
                id: ratePortrait

                anchors.centerIn: parent
                rateIndex: root.rateIndex
                onPicked: index => root.rateIndex = index
            }
        }
        BarButton {
            id: volumeButton

            visible: !root.still
            anchors.verticalCenter: parent.verticalCenter
            width: utilities.column
            source: ControlImages.darkIconSource("Volume_Icon")
            iconSize: 22
            onClicked: volumePopup.open()

            Popup {
                id: volumePopup

                // A modal as every other (DrawModal).
                readonly property DrawMenu draw: DrawMenu {}
                // It lets go as it starts to close, not when it has faded: the tap after
                // a choice is for what is behind (DrawModal::letGo()).
                onAboutToShow: volumePopup.draw.open = true
                onAboutToHide: volumePopup.draw.letGo()
                modal: !volumePopup.visible || volumePopup.draw.open
                dim: false
                // Android's Back closes it, not what lies under it.
                focus: true
                x: (volumeButton.width - width) / 2
                y: -height - 8
                width: 56
                height: 200
                padding: 8

                background: Rectangle {
                    color: Qt.rgba(18 / 255, 18 / 255, 23 / 255, 0.95)
                    radius: 12
                }

                CustomSlider {
                    anchors.fill: parent
                    padding: 0
                    orientation: Qt.Vertical
                    to: 100.0
                    value: root.volume * 100
                    onMoved: {
                        root.volume = value / 100
                        // Dragging broke the binding: back to following it.
                        value = Qt.binding(function (): real { return root.volume * 100 })
                    }
                }
            }
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: utilities.column
            source: ControlImages.darkIconSource("FullScreen_Icon")
            iconSize: 20
            onClicked: root.fullScreenTapped()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: utilities.column
            source: root.playlistIcon
            onClicked: root.playlistTapped()
        }
    }

    // Landscape: one row, the transport on the centre line between two sides.
    Item {
        id: wide

        readonly property real sideWidth: (width - transport.width) / 2

        visible: !root.compact
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12

        Row {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            BarButton {
                source: ControlImages.darkIconSource("Menu_Icon")
                iconSize: 22
                onClicked: root.menuTapped()
            }
            PlaybackRateControl {
                id: rateLandscape

                visible: !root.still
                anchors.verticalCenter: parent.verticalCenter
                listAtLeft: true
                rateIndex: root.rateIndex
                onPicked: index => root.rateIndex = index
            }
        }

        Row {
            id: transport

            anchors.centerIn: parent
            spacing: 24

            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                source: root.shuffleIcon
                iconSize: 26
                dot: root.shuffle
                onClicked: root.shuffleTapped()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                source: ControlImages.darkIconSource("Previous_Icon")
                onClicked: root.playPreviousFile()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                width: 56
                height: 56
                visible: !root.still
            source: root.playIcon
                iconSize: 56
                onClicked: root.togglePlay()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                source: ControlImages.darkIconSource("Next_Icon")
                onClicked: root.playNextFile()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                source: root.loopIcon
                iconSize: 26
                dot: root.loopMode !== 0
                onClicked: root.loopTapped()
            }
        }

        // The slider takes what the side leaves (the buttons 36 dp here, as
        // the side is narrower than the design's own row).
        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter

            AudioControl {
                visible: !root.still
                anchors.verticalCenter: parent.verticalCenter
                sliderWidth: Math.max(40, Math.min(96, wide.sideWidth - 124))
                volume: root.volume
                onVolumeEdited: volume => root.volume = volume
            }
            Item {
                width: 8
                height: 1
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                width: 36
                source: ControlImages.darkIconSource("FullScreen_Icon")
                iconSize: 20
                onClicked: root.fullScreenTapped()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                width: 36
                source: root.playlistIcon
                onClicked: root.playlistTapped()
            }
        }
    }
}
