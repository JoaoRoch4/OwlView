// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtMultimedia

// The playback buttons, with play on the screen's centre line (the 2026-10-18
// redesign). Portrait (compact) has two rows: the transport (shuffle,
// previous, play, next, loop, in five columns) and the utilities (the file
// browser on the left edge, rate, full screen, the playlist on the right
// edge, the sides of their drawers). Landscape has one row: the files and
// rate on the left, the transport centred, full screen and the playlist
// on the right. Info sits in the top corner since the handoff of
// 2026-10-23 (Main.qml). The buttons only report taps; what
// they change lives in C++ (PlayerSession's loop mode, PlaylistModel's
// shuffle). A picture on show (still) has nothing to play: no play nor rate.
// No volume here: it is Android's, by the phone's own keys (the user,
// 2026-12-23: "faz a intensidade do app ser a mesma do android", "Sem barra
// proprio").
Item {
    id: root

    required property MediaPlayer mediaPlayer
    // Portrait's two rows.
    property bool compact: false
    // A video from the web, held until more of it comes: it plays on by
    // itself, so the button pauses.
    property bool waiting: false
    readonly property bool playing: root.waiting || root.mediaPlayer.playbackState === MediaPlayer.PlayingState
    property bool shuffle: false
    // PlayerSession.LoopMode: 0 off, 1 the current entry, 2 the playlist.
    property int loopMode: 0
    property bool isPlaylistVisible: false
    // A picture on show: play and the rate go.
    property bool still: false
    property int rateIndex: 2
    readonly property real playbackRate: root.rates[root.rateIndex]
    // The rates offered, in the bar's menu (RateMenu) and in the settings.
    // final: its elements read in compiled code (SettingsPanel).
    final readonly property list<real> rates: [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0, 2.5]
    // The rates' menu is open: the controls stay (README §1).
    property bool popupOpen: false

    // LoopMode's: one entry's has a 1 in it.
    readonly property url loopIcon: ControlImages.barIcon(root.loopMode === 1 ? "repeat-1" : "repeat")
    readonly property url playIcon: ControlImages.barIcon(root.playing ? "pause" : "play")

    // Paused while it waited: it won't play on.
    signal waitStopped()
    signal playNextFile()
    signal playPreviousFile()
    signal shuffleTapped()
    signal loopTapped()
    signal menuTapped()
    signal fullScreenTapped()
    signal playlistTapped()
    // The rate's button: its menu opens above it.
    signal rateTapped(Item button)

    // "1.0x", "1.25x".
    function rateLabel(rate: real): string {
        return rate.toFixed(rate * 10 % 1 ? 2 : 1) + "x"
    }

    function togglePlay() {
        if (root.waiting) {
            root.waitStopped()
            return
        }
        root.playing ? root.mediaPlayer.pause() : root.mediaPlayer.play()
    }

    implicitHeight: root.compact ? 128 : 72

    // Portrait: the transport, play in the middle column, so on the screen's
    // centre line.
    Row {
        id: transportRow

        // 72 dp, or a fifth of the floating panel, narrower than the five.
        readonly property real column: Math.min(72, root.width / 5)

        visible: root.compact
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        height: 76

        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: transportRow.column
            height: 48
            source: ControlImages.barIcon("shuffle")
            iconSize: 24
            active: root.shuffle
            onClicked: root.shuffleTapped()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: transportRow.column
            height: 48
            source: ControlImages.barIcon("previous")
            onClicked: root.playPreviousFile()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: transportRow.column
            height: 64
            visible: !root.still
            source: root.playIcon
            iconSize: 48
            onClicked: root.togglePlay()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: transportRow.column
            height: 48
            source: ControlImages.barIcon("next")
            onClicked: root.playNextFile()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: transportRow.column
            height: 48
            source: root.loopIcon
            iconSize: 24
            active: root.loopMode !== 0
            onClicked: root.loopTapped()
        }
    }

    // Portrait: the utilities, in equal columns.
    Row {
        id: utilities

        // Files, rate, full screen, playlist; a picture's three.
        readonly property real column: width / (root.still ? 3 : 4)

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
            source: ControlImages.barIcon("files")
            iconSize: 26
            onClicked: root.menuTapped()
        }
        Item {
            visible: !root.still
            width: utilities.column
            height: parent.height

            PlaybackRateControl {
                id: ratePortrait

                objectName: "ratePortrait"
                anchors.centerIn: parent
                text: root.rateLabel(root.playbackRate)
                menuOpen: root.popupOpen
                onClicked: root.rateTapped(ratePortrait)
            }
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: utilities.column
            source: ControlImages.barIcon("full-screen")
            iconSize: 22
            onClicked: root.fullScreenTapped()
        }
        BarButton {
            anchors.verticalCenter: parent.verticalCenter
            width: utilities.column
            source: ControlImages.barIcon("playlist")
            active: root.isPlaylistVisible
            onClicked: root.playlistTapped()
        }
    }

    // Landscape: one row, the transport on the centre line between two sides.
    Item {
        visible: !root.compact
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12

        Row {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            BarButton {
                source: ControlImages.barIcon("files")
                iconSize: 26
                onClicked: root.menuTapped()
            }
            PlaybackRateControl {
                id: rateLandscape

                objectName: "rateLandscape"
                visible: !root.still
                anchors.verticalCenter: parent.verticalCenter
                text: root.rateLabel(root.playbackRate)
                menuOpen: root.popupOpen
                onClicked: root.rateTapped(rateLandscape)
            }
        }

        Row {
            id: transport

            anchors.centerIn: parent
            spacing: 24

            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                source: ControlImages.barIcon("shuffle")
                iconSize: 24
                active: root.shuffle
                onClicked: root.shuffleTapped()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                source: ControlImages.barIcon("previous")
                onClicked: root.playPreviousFile()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                width: 56
                height: 56
                visible: !root.still
                source: root.playIcon
                iconSize: 44
                onClicked: root.togglePlay()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                source: ControlImages.barIcon("next")
                onClicked: root.playNextFile()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                source: root.loopIcon
                iconSize: 24
                active: root.loopMode !== 0
                onClicked: root.loopTapped()
            }
        }

        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter

            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                width: 36
                source: ControlImages.barIcon("full-screen")
                iconSize: 22
                onClicked: root.fullScreenTapped()
            }
            BarButton {
                anchors.verticalCenter: parent.verticalCenter
                width: 36
                source: ControlImages.barIcon("playlist")
                active: root.isPlaylistVisible
                onClicked: root.playlistTapped()
            }
        }
    }
}
