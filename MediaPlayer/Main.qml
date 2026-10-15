// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Window
import QtQuick.Controls.Fusion
import QtMultimedia
import QtQuick.Effects
import MediaControls
import Config
import io.qt.filenameprovider

ApplicationWindow {
    id: root
    width: 1200
    height: 780
    minimumHeight: 460
    minimumWidth: 640
    visible: true
    color: videoOutput.fullScreen ? "black" : Config.mainColor
    title: qsTr("Multimedia Player")
    required property url source
    required property list<string> nameFilters
    required property int selectedNameFilter

    property alias metadataInfo: settingsInfo.metadataInfo
    property alias tracksInfo: settingsInfo.tracksInfo

    function setFullScreen(on) {
        if (on === videoOutput.fullScreen || (on && !mediaPlayer.hasVideo)) {
            return
        }
        on ? root.showFullScreen() : root.showNormal()
        videoOutput.fullScreen = on
    }

    function toggleFullScreen() {
        root.setFullScreen(!videoOutput.fullScreen)
    }

    // Shows the controls if hidden, and (re)starts the timer that hides them.
    function pokeControls() {
        if (!seeker.opacity) {
            if (videoOutput.fullScreen) {
                showControls.start()
            } else {
                seeker.showSeeker.start()
            }
        }
        timer.restart()
    }

    // A single tap on the video, as in the Image Board Helper: it closes an open
    // overlay, brings hidden controls back, or else plays or pauses.
    function tapVideo() {
        if (settingsInfo.visible || playlistInfo.open) {
            closeOverlays()
            return
        }
        if (!seeker.opacity) {
            pokeControls()
            return
        }
        if (mediaPlayer.playbackState === MediaPlayer.PlayingState) {
            mediaPlayer.pause()
            gestures.showBadge("❚❚", false)
        } else {
            mediaPlayer.play()
            gestures.showBadge("▶", false)
        }
        pokeControls()
    }

    function closeOverlays() {
        settingsInfo.visible = false
        playlistInfo.open = false
    }

    function showOverlay(overlay) {
        closeOverlays()
        overlay.visible = true
    }

    function showPlaylist() {
        closeOverlays()
        playlistInfo.open = true
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        onPositionChanged: {
            if (!seeker.opacity) {
                if (videoOutput.fullScreen) {
                    showControls.start()
                } else {
                    seeker.showSeeker.start()
                }
            } else {
                timer.restart()
            }
        }
        onClicked: root.closeOverlays()
    }

    Timer {
        id: timer
        interval: 3000
        onTriggered: {
            if (!seeker.isMediaSliderPressed) {
                if (videoOutput.fullScreen) {
                    hideControls.start()
                } else {
                    seeker.hideSeeker.start()
                }
            } else {
                timer.restart()
            }
        }
    }

    ErrorPopup {
        id: errorPopup
    }

    Label {
        text: qsTr("Click <font color=\"#41CD52\">here</font> to open media file.")
        font.pixelSize: 24
        color: Config.secondaryColor
        anchors.centerIn: parent
        visible: !errorPopup.visible && !videoOutput.visible && !defaultCoverArt.visible

        TapHandler {
            onTapped: menuBar.openFileMenu.open()
        }
    }

    PlayerMenuBar {
        id: menuBar

        anchors.left: parent.left
        anchors.right: parent.right

        visible: !videoOutput.fullScreen

        onFileOpened: (path) => session.open(path)

        nameFilters : root.nameFilters
        selectedNameFilter : root.selectedNameFilter
    }

    TouchMenu {
        id: menuPopup
        x: (parent.width - width) / 2
        y: parent.height - height - 32
        width: root.width - 64
        openFileMenuItem.onClicked: {
            menuPopup.close()
            menuBar.openFileMenu.open()
        }

        openUrlMenuItem.onClicked: {
            menuPopup.close()
            menuBar.openUrlPopup.open()
        }
    }

    MediaDevices {
        id: mediaDevices
        onAudioOutputsChanged: {
            mediaPlayer.audioOutput.device = defaultAudioOutput
        }
    }

    // The playlist (C++), saved across runs.
    PlaylistModel {
        id: playlistModel

        shuffle: playbackControl.isPlaylistShuffled
        loop: playbackControl.isPlaylistLooped
    }

    // Plays the playlist, remembers each entry's position and turns the phone
    // (C++); QML only shows things and passes the user's taps on.
    PlayerSession {
        id: session

        player: mediaPlayer
        playlist: playlistModel
        fullScreen: videoOutput.fullScreen

        onWideVideoOpened: root.setFullScreen(true)
        onResumedPlaying: {
            restartButton.visible = true
            restartTimer.restart()
        }
    }

    MediaPlayer {
        id: mediaPlayer

        // 2x while a finger holds the video.
        playbackRate: gestures.held ? 2 : playbackControl.playbackRate
        videoOutput: videoOutput
        audioOutput: AudioOutput {
            id: audio
            volume: playbackControl.volume
        }
        function updateMetadata() {
            root.metadataInfo.clear()
            root.metadataInfo.read(mediaPlayer.metaData)
        }

        onMetaDataChanged: updateMetadata()
        onActiveTracksChanged: updateMetadata()
        onErrorOccurred: {
            errorPopup.errorMsg = mediaPlayer.errorString
            errorPopup.open()
        }
        onTracksChanged: {
            settingsInfo.tracksInfo.selectedAudioTrack = mediaPlayer.activeAudioTrack
            settingsInfo.tracksInfo.selectedVideoTrack = mediaPlayer.activeVideoTrack
            settingsInfo.tracksInfo.selectedSubtitleTrack = mediaPlayer.activeSubtitleTrack
            updateMetadata()
        }
    }

    VideoOutput {
        id: videoOutput

        anchors.top: fullScreen || Config.isMobileTarget ? parent.top : menuBar.bottom
        anchors.bottom: fullScreen ? parent.bottom : playbackControl.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: fullScreen ? 0 : 20
        anchors.rightMargin: fullScreen ? 0 : 20
        visible: mediaPlayer.hasVideo

        property bool fullScreen: false

        VideoGestures {
            id: gestures

            anchors.fill: parent
            playing: mediaPlayer.playbackState === MediaPlayer.PlayingState
            // In full screen the controls lie over the bottom of the video.
            controlsBand: videoOutput.fullScreen && seeker.opacity
                          ? playbackControl.height + seeker.height : 0

            onSingleTapped: root.tapVideo()
            onCentreDoubleTapped: root.toggleFullScreen()
            onSeekRequested: (seconds) => {
                restartButton.visible = false
                if (mediaPlayer.seekable) {
                    mediaPlayer.position = Math.max(0, Math.min(mediaPlayer.duration,
                                                                mediaPlayer.position + seconds * 1000))
                }
            }
            onSwipedNext: playbackControl.playNextFile()
            onSwipedPrevious: playbackControl.playPreviousFile()
            onSwipedDown: {
                if (videoOutput.fullScreen) {
                    root.toggleFullScreen()
                }
            }
        }
    }

    Image {
        id: defaultCoverArt
        anchors.horizontalCenter: videoOutput.horizontalCenter
        anchors.verticalCenter: videoOutput.verticalCenter
        visible: !videoOutput.visible && mediaPlayer.hasAudio
        source: Images.iconSource("Default_CoverArt", false)
    }

    Rectangle {
        id: background
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.top: seeker.opacity ? seeker.top : playbackControl.top
        color: videoOutput.fullScreen ? "black" : Config.mainColor
        opacity: videoOutput.fullScreen ? 0.75 : 0.5
    }

    Image {
        id: shadow
        source: `icons/Shadow.png`
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
    }

    PlaybackSeekControl {
        id: seeker
        anchors.left: videoOutput.left
        anchors.right: videoOutput.right
        anchors.bottom: playbackControl.top
        mediaPlayer: mediaPlayer

        fullScreenButton.onClicked: root.toggleFullScreen()

        settingsButton.onClicked: !settingsInfo.visible ? root.showOverlay(settingsInfo) : root.closeOverlays()
    }

    PlaybackControl {
        id: playbackControl

        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right

        mediaPlayer: mediaPlayer
        isPlaylistVisible: playlistInfo.open

        onPlayNextFile: session.next()
        onPlayPreviousFile: session.previous()

        playlistButton.onClicked: !playlistInfo.open ? root.showPlaylist() : root.closeOverlays()
        menuButton.onClicked: menuPopup.open()
    }

    // Back to the start: offered for 4 s when an entry that resumed where it
    // was left starts playing. Above the gestures, so its tap stays its own.
    RoundButton {
        id: restartButton

        anchors.right: videoOutput.right
        anchors.bottom: videoOutput.bottom
        anchors.rightMargin: 16
        // Clear of the seek bar, and in full screen of the controls too.
        anchors.bottomMargin: 16 + (!seeker.opacity ? 0
                                    : videoOutput.fullScreen ? playbackControl.height + seeker.height
                                                             : seeker.height)
        width: 64
        height: 64
        visible: false
        text: "<<"
        font.pixelSize: 22
        font.bold: true
        palette.buttonText: "white"
        background: Rectangle {
            radius: width / 2
            color: Qt.rgba(0, 0, 0, 0.6)
        }
        onClicked: {
            mediaPlayer.position = 0
            visible = false
        }

        Timer {
            id: restartTimer
            interval: 4000
            onTriggered: restartButton.visible = false
        }
    }

    MultiEffect {
        source: settingsInfo
        anchors.fill: settingsInfo
        shadowEnabled: settingsInfo.visible
        visible: settingsInfo.visible
    }

    PlaylistInfo {
        id: playlistInfo

        // It places itself: a bottom sheet in portrait, a side panel in
        // landscape.
        playlist: playlistModel
        loopLabel: mediaPlayer.loops === MediaPlayer.Infinite ? qsTr("Repeat one")
                   : playbackControl.isPlaylistLooped ? qsTr("Repeat all") : qsTr("No repeat")
        onLoopTapped: playbackControl.changeLoopMode()

        // A tapped file plays at once, even with shuffle on.
        onItemTapped: (index) => {
            session.play(index)
            root.closeOverlays()
        }
        onFilesChosen: (files) => session.add(files)
        onFolderChosen: (folder) => session.addFolder(folder)
    }

    SettingsInfo {
        id: settingsInfo

        // At most the window's width less the margins: a phone is narrower
        // than the popup's implicit 380.
        width: Math.min(implicitWidth, parent.width - 10)
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: seeker.opacity ? seeker.top : playbackControl.top
        anchors.topMargin: 10
        anchors.rightMargin: 5

        mediaPlayer: mediaPlayer
        selectedAudioTrack: mediaPlayer.activeAudioTrack
        selectedVideoTrack: mediaPlayer.activeVideoTrack
        selectedSubtitleTrack: mediaPlayer.activeSubtitleTrack
        visible: false
    }

    ParallelAnimation {
        id: hideControls

        NumberAnimation {
            targets: [playbackControl, seeker, background, shadow]
            property: "opacity"
            to: 0
            duration: 1000
            easing.type: Easing.InOutQuad
        }
        NumberAnimation {
            target: playbackControl
            property: "anchors.bottomMargin"
            to: -playbackControl.height - seeker.height
            duration: 1000
            easing.type: Easing.InOutQuad
        }
    }

    ParallelAnimation {
        id: showControls

        NumberAnimation {
            targets: [playbackControl, seeker, shadow]
            property: "opacity"
            to: 1
            duration: 1000
            easing.type: Easing.InOutQuad
        }
        NumberAnimation {
            target: background
            property: "opacity"
            to: 0.5
            duration: 1000
            easing.type: Easing.InOutQuad
        }
        NumberAnimation {
            target: playbackControl
            property: "anchors.bottomMargin"
            to: 0
            duration: 1000
            easing.type: Easing.InOutQuad
        }
    }

    // No opening video (the demo streamed Qt's sample from download.qt.io).
    // The saved playlist comes back, its current entry paused where it was;
    // a URL on the command line is added after it and played.
    Component.onCompleted: {
        if (source.toString().length > 0) {
            session.open(source)
        } else {
            session.resume()
        }
    }
}
