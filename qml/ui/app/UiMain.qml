// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

// Delegates and loaders reach outer ids (session, root, controls).
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import QtQuick.Controls.Material
import QtMultimedia
import MediaControls
import Config
import io.qt.filenameprovider

// Everything on the app's window, and what ties it together (the user's
// request of 2026-11-20: "o main.qml faz só o básico e chama um ui_main
// para coordenar"): the player and its C++ objects, the video, the
// controls, the drawers, the settings and the home screen. Main.qml keeps
// the window itself. Its root is a BackScope: Android's Back comes here
// (back()) while there is something to go back to.
BackScope {
    id: root

    // Nothing here takes a touch while a modal is open (DrawModal): Popup's
    // own modal didn't keep a drag that began on a list inside it from the
    // handlers behind (the user, 2026-12-22: "quando você abre um modal, ele
    // continua tocando atrás").
    enabled: !Modals.open

    canGoBack: selectionBar.visible || root.overlayOpen || !home.visible || home.railExpanded || !backStack.atRoot
    onGoBack: root.back()

    // The window (Main.qml's): full screen, and for the C++ objects that
    // need it.
    required property ApplicationWindow window
    required property url source
    // --browse (a developer option): the file browser opens at start.
    required property bool browse


    readonly property bool showingImage: session.image.toString() !== ""
    // In Android's small window over the other apps: the video alone, all of
    // it. Android draws the buttons there, and takes the touches.
    readonly property bool pip: PictureInPicture.active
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
        controls.stopHiding()
        controls.stopHidingSeeker()
        controls.show()
        controls.showSeeker()
        timer.restart()
    }

    function setFullScreen(on: bool) {
        if (on === videoOutput.fullScreen || (on && !mediaPlayer.hasVideo && !root.showingImage)) {
            return
        }
        videoOutput.fullScreen = on
        root.applyWindowState()
    }

    // The Qt window's state, as Preferences says: on Android it stays in
    // full screen while the whole app is (Settings → Appearance), since Qt's
    // showNormal() would bring back the system bars and the room it keeps
    // for the camera (FullScreen.kt).
    function applyWindowState() {
        if (Preferences.windowFullScreen(videoOutput.fullScreen))
            root.window.showFullScreen()
        else
            root.window.showNormal()
    }

    function toggleFullScreen() {
        root.setFullScreen(!videoOutput.fullScreen)
    }

    // The controls are up or coming up, not hidden nor fading out: a tap in
    // the middle then plays or pauses (one during the fade in counts too).
    readonly property bool controlsUp: root.controlsOverVideo
        ? controls.showing || (controls.seeker.opacity > 0 && !controls.hiding)
        : controls.seekerShowing || (controls.seeker.opacity > 0 && !controls.seekerHiding)

    // Shows the controls if hidden or fading out, and (re)starts the timer
    // that hides them.
    function pokeControls() {
        if (root.controlsOverVideo) {
            controls.stopHiding()
            if (controls.seeker.opacity < 1 && !controls.showing)
                controls.show()
        } else {
            controls.stopHidingSeeker()
            if (controls.seeker.opacity < 1 && !controls.seekerShowing)
                controls.showSeeker()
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
            controls.stopShowing()
            controls.hide()
        } else {
            controls.stopShowingSeeker()
            controls.hideSeeker()
        }
    }

    // Hides the controls with no fade (a picture shown), unless something
    // open over the player holds them.
    function hideControlsAtOnce(): void {
        if (root.holdControls)
            return
        timer.stop()
        if (root.controlsOverVideo) {
            controls.hideNow()
        } else {
            controls.stopShowingSeeker()
            controls.hideSeeker()
        }
    }

    // A single tap on the video, YouTube's way (the user's request of
    // 2026-11-15; it used to play or pause wherever it fell): it closes an
    // open overlay, or brings hidden controls back; with them up, a tap in
    // the middle third plays or pauses and one on a side hides them. On a
    // picture it shows or hides the top corner (X, settings, info): the
    // player's own controls stay hidden there (PlayerControls).
    function tapVideo(centre: bool) {
        if (root.overlayOpen) {
            closeOverlays()
            return
        }
        if (root.showingImage) {
            // An animated one pauses and goes on, as a video does.
            if (controls.seeker.opacity && centre && session.imageAnimated) {
                gestures.showIcon(videoOutput.moving.toggle())
                root.pokeControls()
            } else if (controls.seeker.opacity)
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
        if (root.playing) {
            session.stream.stopWaiting()
            mediaPlayer.pause()
            gestures.showIcon("pause")
        } else {
            mediaPlayer.play()
            gestures.showIcon("play")
        }
        pokeControls()
    }

    // Ends the app (the command `quit`: the lists saved, the server closed);
    // asked first only while something would be cut short.
    function askToQuit(): void {
        if (downloadManager.active > 0 || reduceManager.active > 0)
            quitDialog.open()
        else
            appCommands.run("quit")
    }

    function closeOverlays() {
        infoWindow.close()
        appInfoWindow.close()
        cubeWindow.close()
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

    // A search's results as a new playlist named after the search (the
    // user, 2026-12-18: "o resultado da pesquisa poder virar uma playlist"),
    // then shown in the playlist drawer.
    function saveResults(sources: list<url>, name: string): void {
        if (sources.length === 0)
            return
        const row = playlists.create()
        playlists.rename(row, name)
        playlists.at(row).append(sources)
        lists.showTab(String(row))
        root.showPlaylist()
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

    // Tags tapped in an info window: Home's search for them, over whatever
    // was on show; Back returns there.
    function searchTags(text: string): void {
        if (home.visible)
            root.closeOverlays()
        else
            root.showHome()
        home.searchTags(text)
    }

    function hideHome() {
        home.visible = false
    }

    // The X (README §1): the video stops and leaves the playlist's current
    // place (its position kept for Continue watching), and the app goes
    // back to where the video came from, as Back would (the user's request
    // of 2026-12-16: "com o X voltando também"; it used to show Folders).
    function closeVideo() {
        root.setFullScreen(false)
        session.close()
        root.restore(backStack.leavePlayer())
    }

    // Android's Back (BackScope, while canGoBack): the way back through what
    // the user did (BackStack, the user's requests of 2026-11-23 and
    // 2026-12-16): a drawer or the settings reopen on their tab, the player
    // comes back, Home comes back on its tab, folder or search, scrolled
    // where it was. The open rail folds first; For you with nothing before
    // it lets the app go. Whether it took it.
    function back(): bool {
        if (selectionBar.visible) {
            Selection.clear()
            return true
        }
        if (home.visible && !root.overlayOpen) {
            if (home.closeRail())
                return true
            if (backStack.atRoot)
                return false
        }
        root.restore(backStack.back())
        return true
    }

    // Shows place again (BackStack's): the player under it (if something is
    // still loaded there) or Home as it was, and the panel over it.
    function restore(place: backPlace): void {
        root.closeOverlays()
        if (place.player && home.canResume) {
            root.hideHome()
        } else {
            home.reopen(place)
            if (!home.visible)
                root.showHome()
        }
        if (place.panel === "playlist") {
            if (place.tab !== "")
                lists.showTab(place.tab)
            root.showPlaylist()
        } else if (place.panel === "files") {
            if (place.tab !== "")
                fileBrowser.tabs.current = place.tab
            root.showBrowser()
        } else if (place.panel === "settings") {
            if (place.tab !== "")
                settingsPanel.tabs.current = place.tab
            root.showOverlay(settingsPanel)
        }
    }

    // Where the app is now, for Back's history: the panel open (as
    // BackPlace names it) and its tab.
    readonly property string panelOpen: playlistInfo.open ? "playlist"
                                      : fileBrowser.open ? "files"
                                      : settingsPanel.visible ? "settings" : ""
    readonly property string panelTab: playlistInfo.open ? lists.shownTab
                                     : fileBrowser.open ? fileBrowser.tab
                                     : settingsPanel.visible ? settingsPanel.tabs.current : ""
    onPanelOpenChanged: Qt.callLater(root.notePlace)
    onPanelTabChanged: Qt.callLater(root.notePlace)

    // Once per change (Qt.callLater): closing one drawer and opening the
    // next is one step.
    function notePlace(): void {
        backStack.reach(!home.visible, home.tab, home.folderKey, home.searching,
                        home.searchText, home.scrollY, root.panelOpen, root.panelTab)
    }

    BackStack {
        id: backStack
        onAdvanced: UiSounds.play(UiSounds.Advance)
        onWentBack: UiSounds.play(UiSounds.Back)
    }

    // It plays, or waits for more of a video from the web to play on.
    readonly property bool playing: session.stream.waiting
                                    || mediaPlayer.playbackState === MediaPlayer.PlayingState

    // An open drawer pauses the video (by a button or a pull from the edge).
    // Only one that plays (pause() would load a stopped one), and not music,
    // in a video that stands still too (PlayerSession.listening).
    function pauseForDrawer(open: bool) {
        if (open && !session.listening && root.playing) {
            session.stream.stopWaiting()
            mediaPlayer.pause()
        }
    }

    PointerWake {
        anchors.fill: parent
        touched: gestures.touched
        onMoved: {
            if (!controls.seeker.opacity) {
                if (root.controlsOverVideo) {
                    controls.show()
                } else {
                    controls.showSeeker()
                }
            } else {
                timer.restart()
            }
        }
        onClicked: root.closeOverlays()
    }

    // A video paused (not a picture): its controls stay up, YouTube's way
    // (the user's request of 2026-11-16).
    readonly property bool pausedVideo: mediaPlayer.hasVideo && !root.showingImage
                                        && mediaPlayer.playbackState === MediaPlayer.PausedState
                                        && !session.stream.waiting

    // Anything open over the player keeps the controls up (README §1): the
    // panels, the bar's popups, the menus and dialogs.
    readonly property bool holdControls: root.overlayOpen || controls.bar.popupOpen
                                         || playingActions.busy || reducePrompt.opened
                                         || urlPopup.opened || errorPopup.opened

    Timer {
        id: timer
        // The controls hide this long after the last touch (ControlsAnim).
        interval: Config.controlsWait
        onTriggered: {
            if (root.holdControls || root.pausedVideo) {
                timer.restart()
            } else if (!controls.seeker.isMediaSliderPressed) {
                if (root.controlsOverVideo) {
                    controls.hide()
                } else {
                    controls.hideSeeker()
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
        font: PromptText.font
        color: PromptText.color
        anchors.centerIn: parent
        visible: !errorPopup.visible && !videoOutput.visible && !defaultCoverArt.visible
                 && !fileBrowser.open && session.status === ""

        TapHandler {
            onTapped: root.showBrowser()
        }
    }

    // What is under way before playing (yt-dlp resolving a link: the first
    // time it also unpacks itself; a video from the web coming), so the wait
    // isn't a blank screen.
    StatusNotice {
        text: session.status
    }

    PlayerMenuBar {
        id: menuBar

        anchors.left: parent.left
        anchors.right: parent.right

        visible: !videoOutput.fullScreen && !root.pip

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
        // Under the Home a while, or the app away: a paused video or picture
        // is let go of, and loaded back on its return (PlayerRest).
        shown: !home.visible

        reducer: reduceManager

        onWideVideoOpened: root.setFullScreen(true)
        // What Qt and the heap still hold for it goes back too.
        onRested: MemoryCare.release(root.window)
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
            if (!root.pip)
                restartButton.offer()
        }
        // Started at a thumbnail's scrub: the way back to where it was.
        onReturnOffered: (position) => {
            restartButton.visible = false
            if (!root.pip)
                returnButton.show(position)
        }
    }

    // Nothing of the interface over the video (the user's rule of
    // 2026-11-16): full screen, the controls gone, no drawer, menu or home
    // screen. Then the screen may take the video's rate (ScreenRate).
    readonly property bool videoAlone: root.controlsOverVideo && !root.controlsUp
                                       && controls.seeker.opacity === 0 && !root.overlayOpen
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
        mainPlaying: root.playing
        // A thumbnail's rub: that video starts there when it plays soon.
        onPlaceKept: (source, position) => session.startNextAt(source, position)
    }

    // The frame under the finger on the seek bar (C++).
    SeekPreview {
        id: seekPreview

        source: mediaPlayer.source
        stream: session.stream
    }

    // How the player plays what is on show (C++), the info window's last
    // sections.
    MediaInfo {
        id: mediaInfo

        player: mediaPlayer
        window: root.window
        image: session.image
        imageAnimated: session.imageAnimated
    }

    MediaPlayer {
        id: mediaPlayer

        // 2x while a finger holds the video.
        playbackRate: gestures.held ? 2 : controls.bar.playbackRate
        videoOutput: videoOutput.surface
        // At full scale: how loud it is, Android's media volume says. Mute
        // in privacy mode (the user, 2026-12-27: "não pode ter áudio nesse
        // modo"), a binding: switching it off brings the sound back.
        audioOutput: AudioOutput {
            id: audio
            muted: Preferences.blurThumbs
        }
    }

    // Behind the video, over the whole player: completely black in both
    // themes (Colors.videoColor, the user's request of 2026-11-23); the
    // window's own ground would be the theme's (white in light). Home and
    // the drawers lie over it with grounds of their own.
    // Under everything on the window (z: -1): the notice and the menu bar
    // declared above it stay over it.
    Rectangle {
        objectName: "videoBackground"
        anchors.fill: parent
        z: -1
        color: Colors.videoColor
    }

    // The video's frame on screen (VideoStage: the video or the picture,
    // zoomed by a pinch and clipped to it), and the gestures over it, not
    // zoomed. It keeps the id the rest of the window anchors to.
    VideoStage {
        id: videoOutput

        anchors.top: fullScreen || root.pip || Config.isMobileTarget ? parent.top : menuBar.bottom
        // Above the seek bar in portrait (its height, not its top: it slides
        // away when the controls hide, and the video shouldn't follow); the
        // whole height in full screen, for a tall video in portrait and for a
        // picture (picture mode: the window is the picture's).
        readonly property bool whole: fullScreen || root.pip || root.tallVideoBar || root.showingImage
        // The bar's top (PlayerControls.barTop: no anchor reaches into it).
        anchors.bottom: parent.bottom
        anchors.bottomMargin: whole ? 0 : parent.height - controls.barTop
                                          + (root.compactControls ? controls.seeker.implicitHeight : 0)
        anchors.left: parent.left
        anchors.right: parent.right
        // The strip's, one frame for the videos and the pictures.
        readonly property bool wide: fullScreen || root.pip || root.showingImage || Preferences.swipePages
        anchors.leftMargin: wide ? 0 : 20
        anchors.rightMargin: wide ? 0 : 20
        // A picture entry shows here too, in place of the video.
        // A video's thumbnail covers it until its first frame (VideoCover).
        visible: mediaPlayer.hasVideo || root.showingImage || session.cover.source.toString() !== ""

        player: session
        showingImage: root.showingImage
        dragFrame: scrubTimer.from >= 0 || dragEnd.running ? seekPreview.frame : ""
        covered: home.visible
        onComicTapped: root.tapVideo(true)
        onComicNext: controls.bar.playNextFile()
        onComicPrevious: controls.bar.playPreviousFile()
        alone: root.pip
        onRowChosen: (row) => session.goTo(row)

        // Two fingers up or down: the screen's brightness, the badge saying
        // how much (ScreenBrightness).
        Connections {
            target: videoOutput.zoom

            function onSlideStarted(): void {
                ScreenBrightness.begin()
            }

            function onSlid(heights: real): void {
                ScreenBrightness.slide(heights * 1.25)
            }
        }

        Connections {
            target: ScreenBrightness

            function onLevelChanged(): void {
                gestures.showBadge(qsTr("Brightness %1 %").arg(Math.round(ScreenBrightness.level * 100)), false)
            }
        }

        VideoGestures {
            id: gestures

            anchors.fill: parent
            playing: root.playing
            // Zoomed in: one finger moves the picture, a double tap zooms out.
            zoomed: videoOutput.zoom.zoomed
            onPanned: (dx, dy) => videoOutput.zoom.pan(dx, dy)
            onZoomResetRequested: videoOutput.zoom.reset()
            // A picture in full screen: a double tap zooms in where it fell
            // (the user, 2026-12-16: "duplo clique em tela cheia amplia a
            // imagem"). A long one scrolls in the comic view instead.
            zoomOnDoubleTap: root.showingImage && videoOutput.fullScreen && !session.imageLong
            onZoomInRequested: (x, y) => videoOutput.zoom.zoomAt(2.5, x, y)
            // In full screen the controls lie over the bottom of the video
            // (none over a picture: PlayerControls hides itself there).
            controlsBand: videoOutput.fullScreen && controls.seeker.opacity && !root.showingImage
                          ? controls.bar.height + controls.seeker.height + controls.barLift : 0

            onSingleTapped: (centre) => root.tapVideo(centre)
            // A drag sideways seeks: the video (and the seek bar) follow the
            // finger, a seek at most every ScrubPaceAnim's wait; the last one where it lifts.
            onScrubbed: (seconds) => {
                if (!mediaPlayer.seekable) {
                    return
                }
                if (scrubTimer.from < 0) {
                    scrubTimer.from = mediaPlayer.position
                    dragEnd.stop()
                }
                scrubTimer.target = Math.max(0, Math.min(mediaPlayer.duration,
                                                         scrubTimer.from + seconds * 1000))
                // The frame there, over the video; only what has none (a
                // song) has the player seek along.
                seekPreview.request(scrubTimer.target)
                if (!scrubTimer.running) {
                    scrubTimer.start()
                }
                gestures.showBadge((seconds < 0 ? "−" : "+") + Math.abs(Math.round(seconds))
                                   + " s · " + controls.seeker.getTime(scrubTimer.target), true)
                root.pokeControls()
            }
            onScrubFinished: (seconds) => {
                if (scrubTimer.from >= 0) {
                    scrubTimer.stop()
                    mediaPlayer.position = Math.max(0, Math.min(mediaPlayer.duration,
                                                                scrubTimer.from + seconds * 1000))
                    scrubTimer.from = -1
                    dragEnd.restart()
                }
                gestures.showBadge(controls.seeker.getTime(mediaPlayer.position), false)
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
            strip: videoOutput.strip
            seeks: !root.showingImage
            onSwipedNext: {
                if (!videoOutput.strip.swiped(1))
                    controls.bar.playNextFile()
            }
            onSwipedPrevious: {
                if (!videoOutput.strip.swiped(-1))
                    controls.bar.playPreviousFile()
            }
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

        // Another video or picture starts unzoomed.
        Connections {
            target: mediaPlayer

            function onSourceChanged() {
                videoOutput.zoom.reset()
            }
        }
        Connections {
            target: session

            function onImageChanged() {
                videoOutput.zoom.reset()
                // Picture mode: its controls start hidden, at once (after
                // the switch to controls over the picture has shown them;
                // hideControlsNow's fade showed them for a second).
                if (root.showingImage)
                    Qt.callLater(root.hideControlsAtOnce)
                // A long picture goes full screen, to scroll it; leaving it
                // for something else leaves the full screen it asked for.
                if (session.imageLong && !videoOutput.fullScreen && !Preferences.swipePages) {
                    root.setFullScreen(true)
                    root.comicFullScreen = true
                } else if (!session.imageLong && root.comicFullScreen) {
                    root.comicFullScreen = false
                    root.setFullScreen(false)
                }
            }
        }
    }

    Image {
        id: defaultCoverArt
        anchors.horizontalCenter: videoOutput.horizontalCenter
        anchors.verticalCenter: videoOutput.verticalCenter
        visible: !videoOutput.visible && mediaPlayer.hasAudio
        source: Images.plainIconSource("Default_CoverArt")
    }

    // The playback controls (PlayerControls: the seek bar, the bar, its
    // surface and the veil).
    PlayerControls {
        id: controls

        anchors.fill: parent
        alone: root.pip
        // The whole app on the whole screen (Preferences::immersive): the
        // controls clear the camera's cutout; the video under them doesn't.
        anchors.leftMargin: root.SafeArea.margins.left
        anchors.rightMargin: root.SafeArea.margins.right
        player: mediaPlayer
        playerSession: session
        preview: seekPreview
        videoFrame: videoOutput
        overVideo: root.controlsOverVideo
        showingImage: root.showingImage
        covered: home.visible
        compact: root.compactControls
        playlistOpen: playlistInfo.open
        onPlaylistTapped: !playlistInfo.open ? root.showPlaylist() : root.closeOverlays()
        onMenuTapped: !fileBrowser.open ? root.showBrowser() : root.closeOverlays()
        onFullScreenTapped: root.toggleFullScreen()
    }

    // Paused from elsewhere too (the notification, another app's sound, a
    // drawer): the controls come up, and stay while it is.
    // Every core goes to the thumbnail cache: a video would only stutter.
    Connections {
        target: ThumbCache

        function onStageChanged() {
            if (ThumbCache.stage === ThumbCache.Looking)
                mediaPlayer.pause()
        }
    }

    // The small window over the other apps (C++).
    Connections {
        target: PictureInPicture

        function onActiveChanged() {
            if (root.pip) {
                root.closeOverlays()
                videoOutput.zoom.reset()
            } else {
                root.pokeControls()
            }
        }
        // Its X: the video stops there, as on its pause.
        function onClosed() {
            session.stream.stopWaiting()
            mediaPlayer.pause()
        }
    }
    // What goes to the small window when the user leaves the app.
    Binding {
        target: PictureInPicture
        property: "ready"
        value: mediaPlayer.hasVideo && !session.still && root.playing && !root.showingImage && !root.overlayOpen && !home.visible
    }
    Binding {
        target: PictureInPicture
        property: "aspect"
        value: session.videoAspect
    }
    Binding {
        target: PictureInPicture
        property: "frame"
        value: videoOutput.videoRect
    }

    Connections {
        target: mediaPlayer

        function onPlaybackStateChanged() {
            if (root.pausedVideo)
                root.pokeControls()
        }
    }

    // Back to the start (RestartButton), offered for 4 s when an entry that
    // resumed where it was left starts playing. Above the gestures, so its
    // tap stays its own.
    RestartButton {
        id: restartButton

        anchors.right: videoOutput.right
        anchors.bottom: videoOutput.bottom
        anchors.rightMargin: 16
        // Clear of the seek bar, and in full screen of the controls too.
        anchors.bottomMargin: 16 + (!controls.seeker.opacity ? 0
                                    : videoOutput.fullScreen ? controls.bar.height + controls.seeker.height
                                                               + controls.barLift
                                                             : controls.seeker.height)
        onRestartTapped: mediaPlayer.position = 0
    }

    // Where restartButton is: the two never show together.
    ReturnButton {
        id: returnButton

        objectName: "returnButton"
        anchors.right: restartButton.right
        anchors.verticalCenter: restartButton.verticalCenter
        onReturned: (position) => mediaPlayer.position = position
    }

    // The live statistics, at the top: under the corner's buttons in
    // portrait, beside them in landscape. The paused video's menu opens it.
    StatsPanel {
        id: statsPanel

        // The five buttons of 44 dp and their gaps (TopCorner).
        readonly property real cornerRoom: 5 * 48 + 8
        readonly property real room: parent.width - 16 - root.SafeArea.margins.left
                                     - root.SafeArea.margins.right

        objectName: "statsPanel"
        anchors.top: videoOutput.top
        anchors.left: parent.left
        anchors.topMargin: 8 + root.SafeArea.margins.top + (root.compactControls ? 48 : 0)
        anchors.leftMargin: 8 + root.SafeArea.margins.left
        width: Math.min(implicitWidth, root.compactControls ? room : room - cornerRoom)
        player: mediaPlayer
        decoder: mediaInfo.videoDecoder
        wide: !root.compactControls
        offered: mediaPlayer.hasVideo && !root.showingImage && !root.pip && !home.visible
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
            // A search's result goes on through the results only; else on
            // in the order shown (a fixed list's picked one).
            if (playlistInfo.searching())
                session.playResults(lists.shownList, index, playlistInfo.results())
            else
                session.playInOrder(lists.shownList, index, playlistInfo.shownOrder())
            root.closeOverlays()
        }
        // The history's and the online list's +: which playlist, asked.
        onAddToPlaylistTapped: (source) => playlistsDialog.addTo(source)
        // The search's results as a new playlist, named after the search,
        // then shown in the drawer.
        onSaveResultsTapped: (sources, name) => root.saveResults(sources, name)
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
            const added = playlist.appendNew(playlistsDialog.adding)
            playerToast.show(added > 0 ? qsTr("Added to %1").arg(playlist.title)
                                       : qsTr("Already in %1").arg(playlist.title))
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
        onLost: UiSounds.play(UiSounds.Failed)
        onListFailed: (message) => {
            errorPopup.errorMsg = message
            errorPopup.open()
        }
        onSaved: (file, reduce) => {
            UiSounds.play(UiSounds.Downloaded)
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
        onConverted: UiSounds.play(UiSounds.Converted)
        onLost: UiSounds.play(UiSounds.Failed)
        onHeavyFileFound: (source, summary) => {
            reducePrompt.offerDownloaded(source, fileOps.fileName(source), summary)
        }
    }

    // Image Board Helper's server (C++, on the phone alone), while the settings
    // switch it on: downloads the userscript queues land in the managers
    // above.
    ScriptBridge {
        id: scriptBridge

        downloads: downloadManager
        reducer: reduceManager
        debug: debugBridge
    }

    // The app's commands (C++): the log window's command box and the debug
    // bridge run them; home and drawer come back here as signals.
    AppCommands {
        id: appCommands

        window: root.window
        playerSession: session
        mediaLists: lists
        onHomeRequested: (tab) => {
            if (tab !== "")
                home.show(tab)
            root.showHome()
        }
        onThumbCacheRequested: (stop) => {
            if (stop)
                ThumbCache.stop()
            else
                ThumbCache.start()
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

    // The debug bridge (/debug/* on the debug app's server, src/debugbridge.h):
    // what is on screen, as only this file knows it; its commands are the
    // app's. In the release app it does nothing.
    DebugBridge {
        id: debugBridge

        window: root.window
        playerSession: session
        mediaLists: lists
        commands: appCommands
        homeShown: home.visible
        homeTab: home.tab
        drawer: playlistInfo.open ? "playlist"
              : fileBrowser.open ? "browser"
              : settingsPanel.visible ? "settings" : ""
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
        onRemoved: UiSounds.play(UiSounds.Removed)
        onReduceRequested: url => reducePrompt.ask(url, fileOps.fileName(url))
        onAddToRequested: url => playlistsDialog.addTo(url)
        onAddManyToRequested: sources => playlistsDialog.addAll(sources)
        onTagSearchRequested: text => root.searchTags(text)
    }

    // A web link another app opened (AutorTodo, 2026-11-28): watch it now
    // or download it; OpenWith says which links ask (linkprompt.h).
    LinkChoice {
        id: linkChoice

        onWatchChosen: (link, title) => root.playOpened(link, title)
        onDownloadChosen: link => root.downloadShared(link.toString(), false, "", "", "")
    }

    // Android's own entries to the app (the manifest's Gallery, PlayMusic and
    // Files): Home's Folders, the Music folder or the storage.
    function showPlace(place: string) {
        if (place === "gallery") {
            home.show("folders")
            root.showHome()
        } else if (place === "music" || place === "files") {
            root.hideHome()
            if (place === "music")
                fileBrowser.openMusic()
            else
                fileBrowser.openStorage()
            root.showBrowser()
        } else if (place === "downloads" || place === "conversions") {
            // A notification's tap, the drawer over whatever is on show.
            fileBrowser.tabs.current = place
            root.showBrowser()
        } else if (place === "player" && session.currentSource.toString() !== "") {
            root.closeOverlays()
            root.hideHome()
        }
    }

    // What another app handed over, played: the overlays and Home go.
    function playOpened(link: url, title: string) {
        root.closeOverlays()
        root.hideHome()
        session.playOutside(link, title)
    }

    // A file or link another app hands over while this one runs ("Open
    // with"): it plays at once, as one given at the start (main.cpp), or a
    // web link asks first (ask), unless the Image Board Helper sent it.
    Connections {
        target: OpenWith

        // title: the sender's name for a link (the Image Board Helper's).
        function onOpened(url: url, title: string, ask: bool) {
            if (ask)
                linkChoice.ask(url, title)
            else
                root.playOpened(url, title)
        }

        // The share sheet's "Download video", or a link opened to be
        // downloaded (Image Board Helper's ⬇ App and ⚡ 1080p, with its post).
        function onDownloadRequested(link: string, reduce: bool, postUrl: string, postSite: string,
                                     postId: string) {
            root.downloadShared(link, reduce, postUrl, postSite, postId)
        }

        // "Additional settings in the app" in the system's App info.
        function onSettingsAsked(): void {
            root.showOverlay(settingsPanel)
        }

        // The gallery's, the music's or the files' entry.
        function onPlaceAsked(place: string): void {
            root.showPlace(place)
        }
    }

    // A link shared to "Download video": queued, and the screen handed back
    // to the app it came from while it downloads in the background; reduce:
    // converted to 1080p once saved, if past the hardware decoder; postUrl,
    // postSite and postId: the image board's post, empty for none.
    function downloadShared(link: string, reduce: bool, postUrl: string, postSite: string,
                            postId: string) {
        const queued = link.length > 0
            && downloadManager.downloadPost(link, reduce, postUrl, postSite, postId)
        if (queued) {
            OpenWith.returnToSender(reduce ? qsTr("Downloading %1 to convert it to 1080p").arg(FileNames.shown(link))
                                           : qsTr("Downloading %1").arg(FileNames.shown(link)))
        } else {
            errorPopup.errorMsg = qsTr("What was shared holds no link to download.")
            errorPopup.open()
        }
    }

    readonly property bool overlayOpen: infoWindow.visible || settingsPanel.visible
                                        || playlistInfo.open || fileBrowser.open
    // The side bands kept from Android's back gesture (SystemGestures).
    function excludeEdges() {
        // On the home screen the left band too: its rail comes back with a
        // swipe from there (RailSwipe).
        SystemGestures.excludeSideBands((height - edges.bandHeight) / 2, edges.bandHeight,
                                        home.visible ? 0 : edges.bandHeight, edges.bandWidth)
    }
    onWidthChanged: Qt.callLater(root.excludeEdges)
    onHeightChanged: Qt.callLater(root.excludeEdges)

    // The pulls from the edges: the drawers from the sides, the hidden
    // controls from the bottom.
    EdgePulls {
        id: edges

        anchors.fill: parent
        leftDrawer: fileBrowser
        rightDrawer: playlistInfo
        blocked: root.overlayOpen
        controlsHidden: !controls.seeker.opacity
        onOpening: root.closeOverlays()
        onPulledUp: root.pokeControls()
    }

    // The drag-to-seek's throttle: where the drag began and where it is.
    Timer {
        id: scrubTimer

        property real from: -1
        property real target: 0
        readonly property ScrubPaceAnim anim: ScrubPaceAnim {}

        interval: scrubTimer.anim.waitDuration
        onTriggered: {
            if (seekPreview.frame.toString() === "") {
                mediaPlayer.position = scrubTimer.target
            }
        }
    }

    // The drag ended: its last frame stays over the video until the player
    // has its own there, later when that comes from the web.
    Timer {
        id: dragEnd

        readonly property ScrubPaceAnim anim: ScrubPaceAnim {}

        interval: dragEnd.anim.waitDuration * 2
        onTriggered: session.stream.waiting ? dragEnd.restart() : seekPreview.clear()
    }

    // What to do with the files ticked, over the list they are in: Home's, or
    // the file browser's.
    SelectionBar {
        id: selectionBar

        readonly property bool inBrowser: fileBrowser.open && fileBrowser.tab === "files"

        objectName: "selectionBar"
        z: 3
        fileActions: fileOps
        backdrop: selectionBar.inBrowser ? fileBrowser : home
        offered: selectionBar.inBrowser || (home.visible && !root.overlayOpen)
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12 + root.SafeArea.margins.bottom
        width: Math.min(460, parent.width - 16)
        onAllAsked: Selection.add(selectionBar.inBrowser ? fileBrowser.shownFiles() : home.shownFiles())
    }

    // The menu a hold on the paused video opens, for what is on show.
    ItemActions {
        id: playingActions

        fileActions: fileOps
        draw: DrawVideoMenu {}
        aspect: videoOutput.aspect
        statsOffered: true
        statsOn: statsPanel.on
        onStatsTapped: statsPanel.on = !statsPanel.on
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
        // It plays on through the rest of its folder; a search's result,
        // through the results only (the user, 2026-12-18).
        onFileChosen: (file) => {
            root.hideHome()
            const results = fileBrowser.results()
            if (results.length > 0)
                session.playAmong(file, results)
            else
                session.playOutside(file, "")
            root.closeOverlays()
        }
        onSaveResultsChosen: (sources, name) => root.saveResults(sources, name)
        onAddChosen: (path) => session.addPath(path)
        onAddToPlaylistChosen: (file) => playlistsDialog.addTo(file)
        onUrlRequested: {
            root.closeOverlays()
            urlPopup.open()
        }
    }

    // The one info window (InfoWindow, as every Info in the app) on what is
    // on show: the picture, or what the player plays; how it plays last
    // (MediaInfo). The renderer's details exist only once the window has
    // drawn: read again as it opens.
    InfoWindow {
        id: infoWindow

        source: session.image.toString() !== "" ? session.image : mediaPlayer.source
        extra: mediaInfo.sections
        onAboutToShow: mediaInfo.refresh()
        onSearchFor: (text) => root.searchTags(text)
    }

    // The same window on the app itself: the phone, its CPU, GPU and memory,
    // Android, and each library's version (AppInfo, C++), read as it opens.
    InfoWindow {
        id: appInfoWindow

        objectName: "appInfoWindow"
        heading: qsTr("Technical info")
        alone: true
        gathering: appInfo.busy
        extra: appInfo.sections
        onAboutToShow: appInfo.refresh()
        onDemoHeld: cubeWindow.open()
    }

    // Over the technical info, which is there again once it closes.
    CubeWindow {
        id: cubeWindow
    }

    AppInfo {
        id: appInfo
    }

    ConfirmDialog {
        id: quitDialog

        objectName: "quitDialog"
        question: qsTr("A download or a conversion is under way. Quit and stop it?")
        confirmText: qsTr("Quit")
        onConfirmed: appCommands.run("quit")
    }

    // A window of its own over everything, Home, the player and its
    // controls (TabWindow); its ← is Back.
    SettingsPanel {
        id: settingsPanel

        backdrop: home.visible ? home : videoOutput
        z: 3
        anchors.fill: parent
        visible: false
        onBackTapped: root.back()
        playback: controls.bar
        files: fileBrowser
        downloads: downloadManager
        reducer: reduceManager
        access: appAccess
        bridge: scriptBridge.server
        commands: appCommands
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
    readonly property real cornerOpacity: root.pip ? 0 : (playlistInfo.open || fileBrowser.open)
                                          ? (root.cornerOverDrawers ? 1 : 0)
                                          : infoWindow.visible || settingsPanel.visible
                                            ? 1 : controls.seeker.opacity

    TopCorner {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 8 + root.SafeArea.margins.top
        anchors.rightMargin: 8
        opacity: root.cornerOpacity
        visible: opacity > 0
        settingsOn: settingsPanel.visible
        infoOn: infoWindow.visible
        onCloseTapped: root.closeVideo()
        // Not over an open drawer, whose header leaves room for three.
        readonly property bool playerAlone: !playlistInfo.open && !fileBrowser.open
        pipOffered: playerAlone && PictureInPicture.available && mediaPlayer.hasVideo && !root.showingImage
        endlessOffered: playerAlone && (mediaPlayer.hasVideo || root.showingImage)
        onEndlessSwitched: (on) => playerToast.show(on ? qsTr("Endless scrolling on")
                                                       : qsTr("Endless scrolling off"))
        onWayTurned: (sideways) => playerToast.show(sideways ? qsTr("Scrolling sideways")
                                                             : qsTr("Scrolling up and down"))
        onPipTapped: PictureInPicture.enter()
        onSettingsTapped: settingsPanel.visible ? root.closeOverlays() : root.showOverlay(settingsPanel)
        onInfoTapped: {
            if (infoWindow.visible) {
                infoWindow.close()
            } else {
                root.closeOverlays()
                infoWindow.open()
            }
        }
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
        onVisibleChanged: {
            Qt.callLater(root.excludeEdges)
            Qt.callLater(root.notePlace)
        }
        onPlaceChanged: Qt.callLater(root.notePlace)
        // Where its list is, kept in the place on show (BackStack).
        onScrollYChanged: {
            if (home.visible)
                backStack.keepScroll(home.tab, home.folderKey, home.searching, home.scrollY)
        }
        // It plays on through the rest of its folder; a search's result,
        // through the results only (the user, 2026-12-18).
        onMediaChosen: (source) => {
            root.hideHome()
            // The search's results, or the pictures and the videos of where
            // it was opened: a swipe after another goes through them all.
            const results = home.around()
            if (results.length > 0)
                session.playAmong(source, results)
            else
                session.playOutside(source, "")
        }
        onSaveResultsChosen: (sources, name) => root.saveResults(sources, name)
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
            } else if (key === "info") {
                root.closeOverlays()
                appInfoWindow.open()
            } else if (key === "quit") {
                root.askToQuit()
            } else {
                fileBrowser.tabs.current = key === "downloads" || key === "conversions"
                                           ? key : "files"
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

    // No opening video (the demo streamed Qt's sample from download.qt.io).
    // The saved queue comes back, its current entry paused where it was; a
    // URL on the command line (or "Open with") plays instead.
    // The whole app on the whole screen, switched in Settings.
    Connections {
        target: Preferences

        function onImmersiveChanged() {
            root.applyWindowState()
        }
    }

    Component.onCompleted: {
        Qt.callLater(root.excludeEdges)
        root.applyWindowState()
        // Memory back to the system when the app leaves the screen.
        MemoryCare.watch(root.window)
        // The buttons and the menus sound by themselves.
        UiSounds.watch(root.window)
        UiSounds.play(UiSounds.Start)
        session.restoreQueue(lists.savedQueue)
        // A web link another app opened asks first (LinkChoice), on Home.
        const asks = root.source.toString().length > 0 && OpenWith.startAsks()
        if (root.source.toString().length > 0 && !asks) {
            session.playOutside(root.source, OpenWith.startTitle())
        } else {
            session.resume()
        }
        // The home screen first (README §0), unless a file or link came to
        // play ("Open with", the command line) or the browser was asked for.
        home.visible = (root.source.toString().length === 0 || asks) && !root.browse
        if (asks)
            linkChoice.ask(root.source, OpenWith.startTitle())
        // Where the app starts, for Back (BackStack): on a video nothing
        // changes, so nothing would report it.
        Qt.callLater(root.notePlace)
        if (root.browse) {
            root.showBrowser()
        }
        // Started by the share sheet's "Download video".
        const shared = OpenWith.startDownload()
        if (shared !== "") {
            root.downloadShared(shared, OpenWith.startReduce(), OpenWith.startPostUrl(),
                                OpenWith.startPostSite(), OpenWith.startPostId())
        }
        // Started from the system's App info for the app's settings.
        if (OpenWith.startSettings()) {
            root.showOverlay(settingsPanel)
        }
        // Started from the gallery's, the music's or the files' entry.
        root.showPlace(OpenWith.startPlace())
    }
}
