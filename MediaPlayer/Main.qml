// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

// The comic view's Loader reaches outer ids (session, root, playbackControl).
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import QtQuick.Controls.Material
import QtMultimedia
import MediaControls
import Config
import io.qt.filenameprovider

ApplicationWindow {
    id: root
    width: 1200
    height: 780
    minimumHeight: 460
    // A phone's width, so Termux:X11 (360 dp wide) shows the phone's layout;
    // Android ignores it.
    minimumWidth: 360
    visible: true
    // Very dark grey in full screen too, never OLED black (the user's call).
    color: Config.mainColor
    title: qsTr("Multimedia Player")
    // The controls' Material style follows the app's theme and its accent.
    Material.theme: Config.activeTheme === Config.Theme.Dark ? Material.Dark : Material.Light
    Material.accent: Config.highlightColor
    Material.foreground: Config.secondaryColor
    required property url source
    // --browse (a developer option): the file browser opens at start.
    required property bool browse


    readonly property bool showingImage: session.image.toString() !== ""
    // Portrait: the playback bar's narrow layout (wide in landscape).
    readonly property bool compactControls: width < height
    // A tall video or picture in portrait, not in full screen (README §3): it
    // takes the whole height and the controls lie over it, fading together
    // with the band behind them, as in full screen.
    readonly property bool tallVideoBar: compactControls && !videoOutput.fullScreen
                                         && session.videoTall
    // Picture mode (the user's request, 2026-10-25): a picture takes the
    // whole window and the controls lie over it, hidden from the start; a
    // tap shows them, another hides them.
    readonly property bool controlsOverVideo: videoOutput.fullScreen || tallVideoBar
                                              || showingImage
    // Full screen asked for by a long picture (the comic view), to leave
    // with it.
    property bool comicFullScreen: false
    // Switching between the bar under the video and the controls over it:
    // everything shown again (each way hides its own parts), and the timer
    // hides them the new way.
    onControlsOverVideoChanged: {
        hideControls.stop()
        seeker.hideSeeker.stop()
        showControls.start()
        seeker.showSeeker.start()
        timer.restart()
    }

    function setFullScreen(on: bool) {
        if (on === videoOutput.fullScreen || (on && !mediaPlayer.hasVideo && !root.showingImage)) {
            return
        }
        on ? root.showFullScreen() : root.showNormal()
        videoOutput.fullScreen = on
    }

    function toggleFullScreen() {
        root.setFullScreen(!videoOutput.fullScreen)
    }

    // The controls are up or coming up, not hidden nor fading out: a tap in
    // the middle then plays or pauses (one during the fade in counts too).
    readonly property bool controlsUp: root.controlsOverVideo
        ? showControls.running || (seeker.opacity > 0 && !hideControls.running)
        : seeker.showSeeker.running || (seeker.opacity > 0 && !seeker.hideSeeker.running)

    // Shows the controls if hidden or fading out, and (re)starts the timer
    // that hides them.
    function pokeControls() {
        if (root.controlsOverVideo) {
            hideControls.stop()
            if (seeker.opacity < 1 && !showControls.running)
                showControls.start()
        } else {
            seeker.hideSeeker.stop()
            if (seeker.opacity < 1 && !seeker.showSeeker.running)
                seeker.showSeeker.start()
        }
        timer.restart()
    }

    // Hides the controls now (a tap or a swipe down, a picture shown), the
    // way the timer does, unless something open over the player holds them.
    function hideControlsNow() {
        if (root.holdControls)
            return
        timer.stop()
        if (root.controlsOverVideo) {
            showControls.stop()
            hideControls.start()
        } else {
            seeker.showSeeker.stop()
            seeker.hideSeeker.start()
        }
    }

    // A single tap on the video, YouTube's way (the user's request of
    // 2026-11-15; it used to play or pause wherever it fell): it closes an
    // open overlay, or brings hidden controls back; with them up, a tap in
    // the middle third plays or pauses and one on a side hides them. On a
    // picture it shows or hides the controls.
    function tapVideo(centre: bool) {
        if (root.overlayOpen) {
            closeOverlays()
            return
        }
        if (root.showingImage) {
            if (seeker.opacity)
                root.hideControlsNow()
            else
                root.pokeControls()
            return
        }
        if (!root.controlsUp) {
            pokeControls()
            return
        }
        if (!centre) {
            root.hideControlsNow()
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
        settingsPanel.visible = false
        playlistInfo.open = false
        fileBrowser.open = false
    }

    function showOverlay(overlay: Item) {
        closeOverlays()
        overlay.visible = true
    }

    function showPlaylist() {
        closeOverlays()
        playlistInfo.open = true
    }

    function showBrowser() {
        closeOverlays()
        fileBrowser.open = true
    }

    // The home screen over the player (Back from the player, the X later):
    // what is open closes, and a video that plays pauses, as for a drawer.
    function showHome() {
        root.closeOverlays()
        root.pauseForDrawer(true)
        // Out of full screen first: the home screen isn't immersive, and
        // PlayerSession lets go of the landscape lock with it.
        root.setFullScreen(false)
        root.comicFullScreen = false
        home.visible = true
    }

    function hideHome() {
        home.visible = false
    }

    // The X (README §1): the video stops and leaves the playlist's current
    // place (its position kept for Continue watching), and the home screen
    // shows its folders.
    function closeVideo() {
        root.setFullScreen(false)
        session.close()
        home.show("folders")
        root.showHome()
    }

    // Android's Back, which closes the window when nothing takes it: it
    // closes what is open, leaves the home screen's search or folder, takes
    // the player back to the home screen; only the home screen itself lets
    // the app go.
    onClosing: (close) => {
        if (Qt.platform.os !== "android")
            return
        if (root.overlayOpen) {
            root.closeOverlays()
            close.accepted = false
        } else if (!home.visible) {
            root.showHome()
            close.accepted = false
        } else if (home.back()) {
            close.accepted = false
        }
    }

    // An open drawer pauses the video (by a button or a pull from the edge).
    // Only one that plays (pause() would load a stopped one), and not music.
    function pauseForDrawer(open: bool) {
        if (open && mediaPlayer.hasVideo
                && mediaPlayer.playbackState === MediaPlayer.PlayingState)
            mediaPlayer.pause()
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        onPositionChanged: {
            if (!seeker.opacity) {
                if (root.controlsOverVideo) {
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

    // A video paused (not a picture): its controls stay up, YouTube's way
    // (the user's request of 2026-11-16), ▶ waiting in the middle.
    readonly property bool pausedVideo: mediaPlayer.hasVideo && !root.showingImage
                                        && mediaPlayer.playbackState === MediaPlayer.PausedState

    // Plays or pauses the video, and keeps the controls up a while.
    function togglePlay(): void {
        if (mediaPlayer.playbackState === MediaPlayer.PlayingState)
            mediaPlayer.pause()
        else
            mediaPlayer.play()
        root.pokeControls()
    }

    // Anything open over the player keeps the controls up (README §1): the
    // panels, the bar's popups, the menus and dialogs.
    readonly property bool holdControls: root.overlayOpen || playbackControl.popupOpen
                                         || playingActions.busy || reducePrompt.opened
                                         || urlPopup.opened || errorPopup.opened

    Timer {
        id: timer
        interval: 3000
        onTriggered: {
            if (root.holdControls || root.pausedVideo) {
                timer.restart()
            } else if (!seeker.isMediaSliderPressed) {
                if (root.controlsOverVideo) {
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

    UrlPopup {
        id: urlPopup

        session: session
        onLinkOpened: root.hideHome()
    }

    Label {
        text: qsTr("Click <font color=\"%1\">here</font> to open media file.").arg(Config.highlightColor)
        font.pixelSize: 24
        color: Config.secondaryColor
        anchors.centerIn: parent
        visible: !errorPopup.visible && !videoOutput.visible && !defaultCoverArt.visible
                 && !fileBrowser.open && session.status === ""

        TapHandler {
            onTapped: root.showBrowser()
        }
    }

    // What is under way before playing (yt-dlp resolving a link: the first
    // time it also unpacks itself), so the wait isn't a blank screen.
    // What is under way before playing (a link resolving).
    StatusNotice {
        text: session.status
    }

    PlayerMenuBar {
        id: menuBar

        anchors.left: parent.left
        anchors.right: parent.right

        visible: !videoOutput.fullScreen

        onOpenFileRequested: root.showBrowser()
        onOpenUrlRequested: urlPopup.open()
    }

    MediaDevices {
        id: mediaDevices
        onAudioOutputsChanged: {
            mediaPlayer.audioOutput.device = defaultAudioOutput
        }
    }

    // The playlists (C++), saved across runs.
    PlaylistLibrary {
        id: playlists
    }

    // Every list (C++): the playlists, the history and the online list, the
    // queue that plays (saved, and back at start) and the drawer's tab. What
    // the player played, renamed or lost reaches every list through here.
    MediaLists {
        id: lists

        library: playlists
        positions: session.positions
        queue: session.queue
    }

    // Plays a queue (a playlist, or a frozen copy of the list played from),
    // remembers each entry's position and turns the phone (C++); QML only
    // shows things and passes the user's taps on.
    PlayerSession {
        id: session

        player: mediaPlayer
        // A link opened goes on through the links watched.
        links: lists.online
        addTarget: lists.addTarget
        fullScreen: videoOutput.fullScreen

        reducer: reduceManager

        onWideVideoOpened: root.setFullScreen(true)
        // An empty playlist chosen to play: shown, to be filled.
        onEmptyQueueChosen: root.showPlaylist()
        onPlayed: (source, title) => lists.record(source, title)
        onDescribed: (source, title, durationMs, image) => {
            lists.describe(source, title, durationMs, image)
        }
        onSourceMoved: (from, to) => lists.relocateAll(from, to)
        onSourceRemoved: (url) => lists.removeAll(url)
        // Too heavy for the hardware decoder: where a 1080p copy would go.
        onHeavyVideoOpened: (source, summary) => {
            reducePrompt.offer(source, fileOps.fileName(source), summary)
        }
        onLinkFailed: (message) => {
            errorPopup.errorMsg = message
            errorPopup.open()
        }
        // The player's errors, once PlayerSession has nothing left to try (a
        // link is resolved again first).
        onPlaybackFailed: (message) => {
            errorPopup.errorMsg = message
            errorPopup.open()
        }
        onLeaveFullScreen: root.setFullScreen(false)
        // A folder's + in the browser: its spinner turns into ✓ and a toast.
        onFolderAdded: (folder, folderName, count, playlist) => {
            fileBrowser.folderAdded(folder, folderName, count, playlist)
            // From the home screen's rail ("Add this folder"): said there.
            if (home.visible && !fileBrowser.open)
                home.folderAdded(folderName, count, playlist)
        }
        onResumedPlaying: {
            restartButton.visible = true
            restartTimer.restart()
        }
        // Started at a thumbnail's scrub: the way back to where it was.
        onReturnOffered: (position) => {
            restartButton.visible = false
            returnButton.show(position)
        }
    }

    // Nothing of the interface over the video (the user's rule of
    // 2026-11-16): full screen, the controls gone, no drawer, menu or home
    // screen. Then the screen may take the video's rate (ScreenRate).
    readonly property bool videoAlone: root.controlsOverVideo && !root.controlsUp
                                       && seeker.opacity === 0 && !root.overlayOpen
                                       && !home.visible

    // The screen's refresh rate (C++): the phone's own for the interface, in
    // step with the video while it plays alone, or with a thumbnail's
    // preview while it plays.
    ScreenRate {
        videoFps: mediaPlayer.playbackState === MediaPlayer.PlayingState ? session.videoFps : 0
        videoAlone: root.videoAlone
        previewFps: scenePreview.playing ? scenePreview.fps : 0
    }

    // The scene preview of a held video thumbnail (C++), for the playlist and
    // the file browser.
    ScenePreview {
        id: scenePreview

        // Play mode plays a held picture only while this doesn't play.
        mainPlaying: mediaPlayer.playbackState === MediaPlayer.PlayingState
        // A thumbnail's rub: that video starts there when it plays soon.
        onPlaceKept: (source, position) => session.startNextAt(source, position)
    }

    // The frame under the finger on the seek bar (C++).
    SeekPreview {
        id: seekPreview

        source: mediaPlayer.source
    }

    // What plays and how (C++), for the settings panel's info tab.
    MediaInfo {
        id: mediaInfo

        player: mediaPlayer
        window: root
        image: session.image
        imageAnimated: session.imageAnimated
    }

    MediaPlayer {
        id: mediaPlayer

        // 2x while a finger holds the video.
        playbackRate: gestures.held ? 2 : playbackControl.playbackRate
        videoOutput: videoSurface
        audioOutput: AudioOutput {
            id: audio
            volume: playbackControl.volume
        }
    }

    // The video's frame on screen: the video (or the picture) inside it,
    // zoomed by a pinch (PinchZoom) and clipped to it, and the gestures over
    // it, not zoomed. It keeps the id the rest of the window anchors to.
    Item {
        id: videoOutput

        anchors.top: fullScreen || Config.isMobileTarget ? parent.top : menuBar.bottom
        // Above the seek bar in portrait (its height, not its top: it slides
        // away when the controls hide, and the video shouldn't follow); the
        // whole height in full screen, for a tall video in portrait and for a
        // picture (picture mode: the window is the picture's).
        readonly property bool whole: fullScreen || root.tallVideoBar || root.showingImage
        anchors.bottom: whole ? parent.bottom : playbackControl.top
        anchors.bottomMargin: !whole && root.compactControls ? seeker.implicitHeight : 0
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: fullScreen || root.showingImage ? 0 : 20
        anchors.rightMargin: fullScreen || root.showingImage ? 0 : 20
        // A picture entry shows here too, in place of the video.
        visible: mediaPlayer.hasVideo || root.showingImage
        clip: zoom.zoomed

        property bool fullScreen: false

        VideoOutput {
            id: videoSurface

            anchors.fill: parent
            // In full screen a video of nearly the screen's shape fills it,
            // cropping a sliver (2560x1080 on this phone loses 6 % of its
            // width, the user's request of 2026-11-16); any other keeps its
            // bars.
            fillMode: videoOutput.fullScreen
                      && session.cropsToFill(session.videoAspect,
                                             videoOutput.width / Math.max(1, videoOutput.height))
                      ? VideoOutput.PreserveAspectCrop : VideoOutput.PreserveAspectFit
            // Scaled about its top left, then moved (PinchZoom keeps the
            // two so the zoomed video always covers the frame).
            transform: [
                Scale {
                    xScale: zoom.zoom
                    yScale: zoom.zoom
                },
                Translate {
                    x: zoom.offsetX
                    y: zoom.offsetY
                }
            ]

            // A long one is the comic view's (ComicView, below), in strips.
            Image {
                anchors.fill: parent
                visible: root.showingImage && !session.imageAnimated && !session.imageVector
                         && !session.imageLong
                source: session.imageAnimated || session.imageVector || session.imageLong
                        ? "" : session.image
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                autoTransform: true
                // The screen's pixels at most: a camera photo in full would be a
                // texture of tens of MB.
                sourceSize.width: width * Screen.devicePixelRatio
                sourceSize.height: height * Screen.devicePixelRatio
            }

            // Zoomed in, the picture again at three times the screen's pixels,
            // over the first once decoded: sharp up close, and loaded only
            // then (a camera photo in full would be tens of MB).
            Image {
                anchors.fill: parent
                visible: zoom.zoom > 1.5 && status === Image.Ready
                source: zoom.zoom > 1.5 && !session.imageAnimated && !session.imageVector
                        && !session.imageLong ? session.image : ""
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                autoTransform: true
                sourceSize.width: width * Screen.devicePixelRatio * 3
                sourceSize.height: height * Screen.devicePixelRatio * 3
            }

            AnimatedImage {
                anchors.fill: parent
                visible: session.imageAnimated
                source: session.imageAnimated ? session.image : ""
                fillMode: Image.PreserveAspectFit
                asynchronous: true
            }

            // An SVG (VectorPicture.qml), loaded only while one shows.
            Loader {
                id: vectorPicture

                anchors.fill: parent
                active: session.imageVector
                source: "VectorPicture.qml"
            }
            Binding {
                target: vectorPicture.item
                property: "source"
                value: session.image
                when: vectorPicture.status === Loader.Ready
            }
        }

        VideoGestures {
            id: gestures

            anchors.fill: parent
            playing: mediaPlayer.playbackState === MediaPlayer.PlayingState
            // Zoomed in: one finger moves the picture, a double tap zooms out.
            zoomed: zoom.zoomed
            onPanned: (dx, dy) => zoom.pan(dx, dy)
            onZoomResetRequested: zoom.reset()
            // In full screen the controls lie over the bottom of the video.
            controlsBand: videoOutput.fullScreen && seeker.opacity
                          ? playbackControl.height + seeker.height + root.barLift : 0

            onSingleTapped: (centre) => root.tapVideo(centre)
            // A drag sideways seeks: the video (and the seek bar) follow the
            // finger, a seek at most every 150 ms; the last one where it lifts.
            onScrubbed: (seconds) => {
                if (!mediaPlayer.seekable) {
                    return
                }
                if (scrubTimer.from < 0) {
                    scrubTimer.from = mediaPlayer.position
                }
                scrubTimer.target = Math.max(0, Math.min(mediaPlayer.duration,
                                                         scrubTimer.from + seconds * 1000))
                if (!scrubTimer.running) {
                    scrubTimer.start()
                }
                gestures.showBadge((seconds < 0 ? "−" : "+") + Math.abs(Math.round(seconds))
                                   + " s · " + seeker.getTime(scrubTimer.target), true)
                root.pokeControls()
            }
            onScrubFinished: (seconds) => {
                if (scrubTimer.from >= 0) {
                    scrubTimer.stop()
                    mediaPlayer.position = Math.max(0, Math.min(mediaPlayer.duration,
                                                                scrubTimer.from + seconds * 1000))
                    scrubTimer.from = -1
                }
                gestures.showBadge(seeker.getTime(mediaPlayer.position), false)
            }
            onHeldWhilePaused: (x, y) => {
                const queue = session.queue
                const row = queue ? queue.currentIndex : -1
                if (row >= 0)
                    playingActions.openFor(queue.source(row), queue.name(row), row, gestures, x, y)
            }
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
            // Up brings the controls, down takes them away, neither pausing
            // (YouTube's way); down with them already gone leaves full
            // screen, as it used to.
            onSwipedUp: root.pokeControls()
            onSwipedDown: {
                if (root.controlsUp) {
                    root.hideControlsNow()
                } else if (videoOutput.fullScreen) {
                    root.toggleFullScreen()
                }
            }
        }

        // Over the gestures: one finger passes through to them, a second one
        // makes a pinch.
        PinchZoom {
            id: zoom

            anchors.fill: parent
        }

        // A long picture (a webtoon's strip) at the screen's width, to scroll
        // down; over the gestures, which it does itself (a tap, swipes).
        Loader {
            anchors.fill: parent
            active: session.imageLong
            sourceComponent: ComicView {
                source: session.image
                imageSize: session.imageSize
                // A picture: shown or hidden controls, wherever it falls.
                onTapped: root.tapVideo(true)
                onSwipedNext: playbackControl.playNextFile()
                onSwipedPrevious: playbackControl.playPreviousFile()
            }
        }

        // Another video or picture starts unzoomed.
        Connections {
            target: mediaPlayer

            function onSourceChanged() {
                zoom.reset()
            }
        }
        Connections {
            target: session

            function onImageChanged() {
                zoom.reset()
                // Picture mode: its controls start hidden (after the switch
                // to controls over the picture has shown them).
                if (root.showingImage)
                    Qt.callLater(root.hideControlsNow)
                // A long picture goes full screen, to scroll it; leaving it
                // for something else leaves the full screen it asked for.
                if (session.imageLong && !videoOutput.fullScreen) {
                    root.setFullScreen(true)
                    root.comicFullScreen = true
                } else if (!session.imageLong && root.comicFullScreen) {
                    root.comicFullScreen = false
                    root.setFullScreen(false)
                }
            }
        }
    }

    // The video darkened under the controls lying over it (YouTube's), so
    // the buttons in its middle read on any frame. It takes no touch. Only
    // under the bar, portrait or landscape: the floating panel's shadow sets
    // it apart instead (the user, 2026-11-20: "deixa o véu nos controles
    // fixos").
    Rectangle {
        anchors.fill: videoOutput
        visible: root.controlsOverVideo && !root.floatingControls && !root.showingImage
                 && mediaPlayer.hasVideo
        color: "#121212"
        opacity: 0.4 * seeker.opacity
    }

    Image {
        id: defaultCoverArt
        anchors.horizontalCenter: videoOutput.horizontalCenter
        anchors.verticalCenter: videoOutput.verticalCenter
        visible: !videoOutput.visible && mediaPlayer.hasAudio
        source: Images.plainIconSource("Default_CoverArt")
    }

    // The controls over the video as a floating panel off the edges, rounded
    // (Haruna's, the user's choice in Settings), instead of a bar across the
    // bottom, with its shadow (ControlsSurface). Four layouts: the bar or the
    // panel, each in portrait (two rows) and landscape (one). The panel is
    // narrower and higher up than the bar (the user, 2026-11-20: "o
    // retângulo do controle menor em modo flutuante e um pouco mais alto"):
    // in portrait 20 dp from each side, in landscape at most 640 dp wide,
    // centered. Lifted by a Translate, not by margins: the show and hide
    // animations move the bar's bottom margin.
    readonly property bool floatingControls: root.controlsOverVideo
        && Preferences.controlsStyle === Preferences.Floating
    // Its room from each side, and how far above the bottom it floats.
    readonly property real barSide: !root.floatingControls ? 0
        : root.compactControls ? 20 : Math.max(28, (root.width - 640) / 2)
    readonly property real barLift: !root.floatingControls ? 0
        : root.compactControls ? 24 : 20

    ControlsSurface {
        id: background
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: root.barSide
        anchors.rightMargin: root.barSide
        anchors.top: seeker.opacity ? seeker.top : playbackControl.top
        floating: root.floatingControls
        fullScreen: videoOutput.fullScreen
        transform: Translate { y: -root.barLift }
    }

    Image {
        id: shadow
        visible: !root.floatingControls
        source: `icons/Shadow.png`
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
    }

    PlaybackSeekControl {
        id: seeker
        anchors.left: videoOutput.left
        anchors.right: videoOutput.right
        // Inside the floating panel's rounded corners.
        anchors.leftMargin: root.barSide + (root.floatingControls ? 14 : 0)
        anchors.rightMargin: root.barSide + (root.floatingControls ? 14 : 0)
        anchors.bottom: playbackControl.top
        transform: Translate { y: -root.barLift }
        mediaPlayer: mediaPlayer
        compact: root.compactControls
        seekable: !root.showingImage
        previewFrame: seekPreview.frame
        onPreviewRequested: (ms) => seekPreview.request(ms)
        onPreviewEnded: seekPreview.clear()
    }

    PlaybackControl {
        id: playbackControl

        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.barSide
        anchors.rightMargin: root.barSide
        transform: Translate { y: -root.barLift }

        mediaPlayer: mediaPlayer
        compact: root.compactControls
        isPlaylistVisible: playlistInfo.open
        still: root.showingImage
        shuffle: session.shuffle
        loopMode: session.loopMode

        onPlayNextFile: session.next()
        onPlayPreviousFile: session.previous()
        onShuffleTapped: session.shuffle = !session.shuffle
        onLoopTapped: session.cycleLoopMode()
        onPlaylistTapped: !playlistInfo.open ? root.showPlaylist() : root.closeOverlays()
        onFullScreenTapped: root.toggleFullScreen()
        // The ☰ button: the file browser, a drawer from the left.
        onMenuTapped: !fileBrowser.open ? root.showBrowser() : root.closeOverlays()
    }

    // Previous, play or pause and next in the video's middle while the
    // controls lie over it (YouTube's); above the gestures, so a tap on a
    // button stays its own and one beside them still reaches the video.
    CenterTransport {
        anchors.centerIn: videoOutput
        opacity: seeker.opacity
        visible: root.controlsOverVideo && !root.showingImage && mediaPlayer.hasVideo
                 && opacity > 0
        playing: mediaPlayer.playbackState === MediaPlayer.PlayingState
        canSkip: session.queue !== null && session.queue.count > 1
        onPlayTapped: root.togglePlay()
        onPreviousTapped: {
            session.previous()
            root.pokeControls()
        }
        onNextTapped: {
            session.next()
            root.pokeControls()
        }
    }

    // Paused from elsewhere too (the notification, another app's sound, a
    // drawer): the controls come up, and stay while it is.
    Connections {
        target: mediaPlayer

        function onPlaybackStateChanged() {
            if (root.pausedVideo)
                root.pokeControls()
        }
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
                                                               + root.barLift
                                                             : seeker.height)
        width: 64
        height: 64
        visible: false
        // Material's insets and padding would shrink the circle.
        padding: 0
        topInset: 0
        bottomInset: 0
        leftInset: 0
        rightInset: 0
        text: "<<"
        font.pixelSize: 22
        font.bold: true
        Material.foreground: "white"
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

    // Where restartButton is: the two never show together.
    ReturnButton {
        id: returnButton

        objectName: "returnButton"
        anchors.right: restartButton.right
        anchors.verticalCenter: restartButton.verticalCenter
        onReturned: (position) => mediaPlayer.position = position
    }

    PlaylistInfo {
        id: playlistInfo
        // Its glass blurs what it covers: Home while it shows, else the
        // video (never the drawer itself).
        backdrop: home.visible ? home : videoOutput

        // Over the home screen when its rail opened it.
        z: home.visible ? 2 : 0
        // It places itself: a drawer from the right in portrait, the whole
        // screen in landscape.
        list: lists.shownList
        lists: lists
        queue: session.queue
        currentSource: session.currentSource
        markLinks: lists.shownTab === "history"
        fileActions: fileOps
        loopMode: session.loopMode
        onLoopTapped: session.cycleLoopMode()

        preview: scenePreview
        cornerRoom: root.cornerOverDrawers ? 136 : 0
        onOpenChanged: root.pauseForDrawer(open)
        // A tapped file plays at once, even with shuffle on.
        // Opened over the home screen by its rail: the player comes forward.
        onItemTapped: (index) => {
            root.hideHome()
            // On in the order shown (a fixed list's picked one).
            session.playInOrder(lists.shownList, index, playlistInfo.shownOrder())
            root.closeOverlays()
        }
        // The history's and the online list's +: which playlist, asked.
        onAddToPlaylistTapped: (source) => playlistsDialog.addTo(source)
        onPlaylistsTapped: playlistsDialog.showPlaylists()
        onAddTapped: root.showBrowser()
        onAddFolderTapped: {
            root.showBrowser()
            fileBrowser.pickFolderFor(lists.addTarget ? lists.addTarget.title : "")
        }
    }

    // Every playlist (the drawer's 🗄, "Add to a playlist…", the history's +):
    // the one picked is shown, or takes what was being added.
    PlaylistsDialog {
        id: playlistsDialog

        library: playlists
        onPicked: (row) => {
            const playlist = playlists.at(row)
            if (playlist === null)
                return
            if (!playlistsDialog.addingSomething) {
                lists.showTab(String(row))
                root.showPlaylist()
                return
            }
            if (playlist.holds(playlistsDialog.adding)) {
                playerToast.show(qsTr("Already in %1").arg(playlist.title))
                return
            }
            playlist.append([playlistsDialog.adding])
            playerToast.show(qsTr("Added to %1").arg(playlist.title))
        }
    }

    // The Downloads tab's, and "Download" in the item menu's.
    DownloadManager {
        id: downloadManager

        // A link downloaded goes into the online list too (the user's report
        // of 2026-11-16), named once yt-dlp names it.
        onLinkAdded: (page) => lists.recordLink(page)
        onLinkNamed: (page, title) => lists.nameLink(page, title)

        // Past the hardware decoder: a conversion offered, once measured, or
        // started for a download asked to be converted (⚡ 1080p).
        onSaved: (file, reduce) => {
            if (reduce)
                reduceManager.reduceIfHeavy(file)
            else
                reduceManager.offerIfHeavy(file)
        }
    }

    // Videos past the hardware decoder reduced to 1080p (C++): the
    // Conversions tab's, the prompt's and the item menu's.
    ReduceManager {
        id: reduceManager

        session: session
        onHeavyFileFound: (source, summary) => {
            reducePrompt.offerDownloaded(source, fileOps.fileName(source), summary)
        }
    }

    // Image Board Helper's server (C++, 127.0.0.1:8745), while the settings
    // switch it on: downloads the userscript queues land in the managers
    // above.
    ScriptBridge {
        id: scriptBridge

        downloads: downloadManager
        reducer: reduceManager
        debug: debugBridge
    }

    // The debug bridge (/debug/* on the debug app's server, src/debugbridge.h):
    // what is on screen, as only this file knows it, and the navigation it
    // asks for. In the release app it does nothing and never signals.
    DebugBridge {
        id: debugBridge

        window: root
        playerSession: session
        mediaLists: lists
        homeShown: home.visible
        homeTab: home.tab
        drawer: playlistInfo.open ? "playlist"
              : fileBrowser.open ? "browser"
              : settingsPanel.visible ? "settings" : ""
        onHomeRequested: (tab) => {
            if (tab !== "")
                home.show(tab)
            root.showHome()
        }
        onDrawerRequested: (which) => {
            if (which === "playlist")
                root.showPlaylist()
            else if (which === "browser")
                root.showBrowser()
            else if (which === "settings")
                root.showOverlay(settingsPanel)
            else
                root.closeOverlays()
        }
    }

    ReducePrompt {
        id: reducePrompt

        reducer: reduceManager
        // The video opened heavy was held while asked (PlayerSession): it
        // plays on, whatever the answer (README §12).
        onClosed: {
            if (justOpened && !downloaded)
                session.continueAfterPrompt()
        }
        onQueued: (waiting) => playerToast.show(waiting ? qsTr("Queued in Conversions")
                                                        : qsTr("Reducing to 1080p — see Conversions"))
    }

    // What a held item offers, in the file browser and the playlist.
    FileActions {
        id: fileOps

        session: session
        downloads: downloadManager
        onFailed: message => {
            errorPopup.errorMsg = message
            errorPopup.open()
        }
        onReduceRequested: url => reducePrompt.ask(url, fileOps.fileName(url))
        onAddToRequested: url => playlistsDialog.addTo(url)
    }

    // A file or link another app hands over while this one runs ("Open
    // with"): it plays at once, as one given at the start (main.cpp).
    Connections {
        target: OpenWith

        // title: the sender's name for a link (the Image Board Helper's).
        function onOpened(url: url, title: string) {
            root.closeOverlays()
            root.hideHome()
            session.playOutside(url, title)
        }

        // The share sheet's "Download video", or a link opened to be
        // downloaded (Image Board Helper's ⬇ App and ⚡ 1080p).
        function onDownloadRequested(link: string, reduce: bool) {
            root.downloadShared(link, reduce)
        }

        // "Additional settings in the app" in the system's App info.
        function onSettingsAsked(): void {
            root.showOverlay(settingsPanel)
        }
    }

    // A link shared to "Download video": queued, and the screen handed back
    // to the app it came from while it downloads in the background; reduce:
    // converted to 1080p once saved, if past the hardware decoder.
    function downloadShared(link: string, reduce: bool) {
        const queued = link.length > 0
            && (reduce ? downloadManager.downloadAndReduce(link) : downloadManager.download(link))
        if (queued) {
            OpenWith.returnToSender(reduce ? qsTr("Downloading %1 to convert it to 1080p").arg(link)
                                           : qsTr("Downloading %1").arg(link))
        } else {
            errorPopup.errorMsg = qsTr("What was shared holds no link to download.")
            errorPopup.open()
        }
    }

    // Pulls from the side edges: the file browser from the left, the playlist
    // from the right, following the finger. A 200 dp band in the middle of
    // each edge, the most Android keeps from its back gesture (SystemGestures);
    // the rest of the edges still go back.
    readonly property real edgeBand: Math.min(200, height)
    readonly property real edgeWidth: 24
    readonly property bool overlayOpen: settingsInfo.visible || settingsPanel.visible
                                        || playlistInfo.open || fileBrowser.open
    function excludeEdges() {
        // On the home screen the left band too: its rail comes back with a
        // swipe from there (RailSwipe).
        SystemGestures.excludeSideBands((height - edgeBand) / 2, edgeBand,
                                        home.visible ? 0 : edgeBand, edgeWidth)
    }
    onWidthChanged: Qt.callLater(root.excludeEdges)
    onHeightChanged: Qt.callLater(root.excludeEdges)

    EdgeDrag {
        x: 0
        y: (root.height - root.edgeBand) / 2
        width: root.edgeWidth
        height: root.edgeBand
        enabled: !root.overlayOpen
        drawer: fileBrowser
        fromLeft: true
        onOpening: root.closeOverlays()
    }
    EdgeDrag {
        x: root.width - root.edgeWidth
        y: (root.height - root.edgeBand) / 2
        width: root.edgeWidth
        height: root.edgeBand
        enabled: !root.overlayOpen
        drawer: playlistInfo
        fromLeft: false
        onOpening: root.closeOverlays()
    }

    // A pull up from the bottom of the video brings the hidden controls back.
    // Above Android's home gesture, which owns the very bottom.
    Item {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: root.edgeWidth
        anchors.rightMargin: root.edgeWidth
        anchors.bottomMargin: 24
        height: 64
        enabled: !seeker.opacity && !root.overlayOpen

        DragHandler {
            target: null
            xAxis.enabled: false
            onActiveTranslationChanged: {
                if (active && activeTranslation.y < -24) {
                    root.pokeControls()
                }
            }
        }
    }

    // The drag-to-seek's throttle: where the drag began and where it is.
    Timer {
        id: scrubTimer

        property real from: -1
        property real target: 0

        interval: 150
        onTriggered: mediaPlayer.position = scrubTimer.target
    }

    // The menu a hold on the paused video opens, for what is on show.
    ItemActions {
        id: playingActions

        fileActions: fileOps
    }

    FileBrowserPanel {
        id: fileBrowser
        // Its glass blurs what it covers: Home while it shows, else the
        // video (never the drawer itself).
        backdrop: home.visible ? home : videoOutput

        // Over the home screen when its rail opened it.
        z: home.visible ? 2 : 0
        preview: scenePreview
        fileActions: fileOps
        downloads: downloadManager
        reducer: reduceManager
        playingLink: session.currentLink
        playingLinkName: session.currentLinkName
        playingSource: session.currentSource
        target: lists.addTarget
        cornerRoom: root.cornerOverDrawers ? 136 : 0
        onOpenChanged: root.pauseForDrawer(open)
        // It plays on through the rest of its folder.
        onFileChosen: (file) => {
            root.hideHome()
            session.playOutside(file, "")
            root.closeOverlays()
        }
        onAddChosen: (path) => session.addPath(path)
        onAddToPlaylistChosen: (file) => playlistsDialog.addTo(file)
        onUrlRequested: {
            root.closeOverlays()
            urlPopup.open()
        }
    }

    SettingsInfo {
        id: settingsInfo

        // At most the window's width less the margins: a phone is narrower
        // than the popup's implicit 380.
        width: Math.min(implicitWidth, parent.width - 10)
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: seeker.opacity ? seeker.top : playbackControl.top
        // Under the top corner's buttons, which open it (README §5–6).
        anchors.topMargin: 56 + root.SafeArea.margins.top
        anchors.rightMargin: 5

        mediaInfo: mediaInfo
        visible: false
    }

    SettingsPanel {
        id: settingsPanel

        z: home.visible ? 2 : 0
        width: Math.min(380, parent.width - 10)
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: seeker.opacity ? seeker.top : playbackControl.top
        anchors.topMargin: 56 + root.SafeArea.margins.top
        anchors.rightMargin: 5
        visible: false
        playback: playbackControl
        files: fileBrowser
        downloads: downloadManager
        reducer: reduceManager
        access: appAccess
        bridge: scriptBridge.server
    }

    // Android's accesses, for the settings panel's Permissions section.
    AppAccess {
        id: appAccess
    }

    // The top corner (README §1), right to left: the X, the gear (settings)
    // and Info, the last two lit while their card is open (one at a time).
    // They fade with the controls and stay while a card is open. Over a
    // drawer only in landscape, where the drawer fills the screen and its
    // header leaves them room; in portrait they would sit on its header's
    // buttons, so they wait for it to close.
    readonly property bool cornerOverDrawers: !root.compactControls
    readonly property real cornerOpacity: (playlistInfo.open || fileBrowser.open)
                                          ? (root.cornerOverDrawers ? 1 : 0)
                                          : settingsInfo.visible || settingsPanel.visible
                                            ? 1 : seeker.opacity

    CircleButton {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 8 + root.SafeArea.margins.top
        anchors.rightMargin: 8
        opacity: root.cornerOpacity
        visible: opacity > 0
        source: "icons/x.svg"
        iconSize: 24
        Accessible.name: qsTr("Close the video")
        onClicked: root.closeVideo()
    }

    CircleButton {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 8 + root.SafeArea.margins.top
        anchors.rightMargin: 56
        opacity: root.cornerOpacity
        visible: opacity > 0
        source: "icons/settings.svg"
        active: settingsPanel.visible
        Accessible.name: qsTr("Settings")
        onClicked: settingsPanel.visible ? root.closeOverlays() : root.showOverlay(settingsPanel)
    }

    CircleButton {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 8 + root.SafeArea.margins.top
        anchors.rightMargin: 104
        opacity: root.cornerOpacity
        visible: opacity > 0
        source: ControlImages.iconSource("Info_Icon")
        active: settingsInfo.visible
        Accessible.name: qsTr("Info")
        onClicked: settingsInfo.visible ? root.closeOverlays() : root.showOverlay(settingsInfo)
    }

    // Messages over the player (a conversion queued), above the controls.
    Toast {
        id: playerToast
    }

    // What the home screen lists (C++): the phone's media (MediaIndex, made
    // by main.cpp), the saved positions and the playlists.
    HomeFeed {
        id: homeFeed

        lists: lists
        positions: session.positions
        active: home.visible
    }

    HomeScreen {
        id: home

        anchors.fill: parent
        feed: homeFeed
        library: playlists
        mediaLists: lists
        fileActions: fileOps
        preview: scenePreview
        downloadsActive: downloadManager.active
        conversionsActive: reduceManager.active
        conversionsAvailable: reduceManager.available
        canResume: session.queue !== null && session.queue.currentIndex >= 0
        // No touch while a drawer or the settings cover it (AutorTodo,
        // 2026-11-20: "a gaveta não tá bloqueando o toque da home"): the
        // drawers' MouseArea stops mouse events only, and Home's lists and
        // its swipe's pointer handlers take touch, so a finger on a drawer
        // still moved Home under it.
        enabled: !root.overlayOpen
        // Main.qml decides at start (Component.onCompleted).
        visible: false
        onVisibleChanged: Qt.callLater(root.excludeEdges)
        // It plays on through the rest of its folder.
        onMediaChosen: (source) => {
            root.hideHome()
            session.playOutside(source, "")
        }
        // Where it was left; an empty one opens the playlist drawer on it
        // (onEmptyQueueChosen).
        onPlaylistChosen: (row) => {
            root.hideHome()
            if (playlists.at(row) !== null && playlists.at(row).count === 0)
                lists.showTab(String(row))
            session.resumeQueue(playlists.at(row))
        }
        onPlaylistOpened: (row) => {
            lists.showTab(String(row))
            root.showPlaylist()
        }
        onListOpened: (tab) => {
            lists.showTab(tab)
            root.showPlaylist()
        }
        onFolderToPlaylist: (folder) => session.addFolder(folder)
        onBrowseStorage: {
            root.hideHome()
            fileBrowser.openStorage()
            root.showBrowser()
        }
        // The rail's windows open over the home screen, so closing one comes
        // back to it; only the player and a file played leave it.
        onWindowChosen: (key) => {
            if (key === "player") {
                root.hideHome()
            } else if (key === "playlist") {
                root.showPlaylist()
            } else if (key === "link") {
                urlPopup.open()
            } else if (key === "settings") {
                root.showOverlay(settingsPanel)
            } else {
                fileBrowser.tab = key === "downloads" ? 1 : key === "conversions" ? 2 : 0
                root.showBrowser()
            }
        }
    }

    // A tap beside a drawer or the settings opened from the home screen
    // closes them, instead of reaching the home screen's tiles.
    MouseArea {
        anchors.fill: parent
        z: 1
        visible: home.visible && root.overlayOpen
        onClicked: root.closeOverlays()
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
        // The surface's own opacity is inside it (ControlsSurface: the bar
        // 0.5, full screen and the floating panel 0.75): whole here.
        NumberAnimation {
            target: background
            property: "opacity"
            to: 1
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
    // The saved queue comes back, its current entry paused where it was; a
    // URL on the command line (or "Open with") plays instead.
    Component.onCompleted: {
        Qt.callLater(root.excludeEdges)
        // Memory back to the system when the app leaves the screen.
        MemoryCare.watch(root)
        session.restoreQueue(lists.savedQueue)
        if (source.toString().length > 0) {
            session.playOutside(source, OpenWith.startTitle())
        } else {
            session.resume()
        }
        // The home screen first (README §0), unless a file or link came to
        // play ("Open with", the command line) or the browser was asked for.
        home.visible = source.toString().length === 0 && !browse
        if (browse) {
            root.showBrowser()
        }
        // Started by the share sheet's "Download video".
        const shared = OpenWith.startDownload()
        if (shared !== "") {
            root.downloadShared(shared, OpenWith.startReduce())
        }
        // Started from the system's App info for the app's settings.
        if (OpenWith.startSettings()) {
            root.showOverlay(settingsPanel)
        }
    }
}
