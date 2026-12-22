// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtMultimedia
import MediaControls
import Config
import io.qt.filenameprovider

// The playback controls (out of UiMain.qml since 2026-11-20, at the user's
// request: "continua separando os controles"): the seek bar and the
// playback bar on their surface, the veil over the video under the bar,
// and previous, play and next in the video's middle while they lie over
// it. It fills the window, as the video's frame does: what it lines up
// with that frame (the veil, the seek bar's width, the middle buttons) it
// takes from its geometry, since an anchor reaches only a parent or a
// sibling. UiMain says when to show and hide them (show(), hide()).
Item {
    id: root

    // None of the player's controls over a picture (the user, 2026-12-16:
    // "Tira os controles do player aparecendo nas imagens"): a tap there
    // brings only the top corner (X, settings, info), which follows the
    // seek bar's fade. Their fades still run, hidden, for that corner.
    // Nor under Home (covered), where nobody sees them: they would go on
    // following the player, the window drawn again each time.
    visible: !root.showingImage && !root.covered

    required property MediaPlayer player
    required property PlayerSession playerSession
    required property SeekPreview preview
    // The video's frame (UiMain's videoOutput).
    required property VideoStage videoFrame
    // The controls lie over the video (full screen, a tall video, a
    // picture), not under it.
    property bool overVideo: false
    property bool showingImage: false
    // Something opaque lies over the whole of them (Home).
    property bool covered: false
    // Portrait: the narrow layout, two rows (wide in landscape).
    property bool compact: false
    // The playlist's drawer open: its button lit.
    property bool playlistOpen: false

    // Over the video, as a floating panel off the edges, rounded (Haruna's,
    // the user's choice in Settings), instead of a bar across the bottom,
    // with its shadow (ControlsSurface). Four layouts: the bar or the panel,
    // each in portrait (two rows) and landscape (one). The panel is narrower
    // and higher up than the bar (the user, 2026-11-20: "o retângulo do
    // controle menor em modo flutuante e um pouco mais alto"): in portrait
    // 20 dp from each side, in landscape at most 640 dp wide, centered.
    // Lifted by a Translate, not by margins: the show and hide animations
    // move the bar's bottom margin.
    readonly property bool floating: root.overVideo
        && Preferences.controlsStyle === Preferences.Floating
    // Its room from each side, and how far above the bottom it floats.
    readonly property real barSide: !root.floating ? 0
        : root.compact ? 20 : Math.max(28, (root.width - 640) / 2)
    readonly property real barLift: !root.floating ? 0
        : root.compact ? 24 : 20

    // The parts UiMain reads.
    readonly property alias seeker: seekBar
    readonly property alias bar: playbackBar
    // Where the bar starts, and the controls with the seek bar while it
    // shows (controlsTop), in the window: what sits above them ends there.
    readonly property real barTop: playbackBar.y
    readonly property real controlsTop: seekBar.opacity ? seekBar.y : playbackBar.y
    // The whole controls' show and hide over the video (UiMain's timing):
    // faded, the bar sliding down off the window and back.
    readonly property bool showing: showControls.running
    readonly property bool hiding: hideControls.running
    function show(): void {
        showControls.start()
    }
    function hide(): void {
        hideControls.start()
    }
    function stopShowing(): void {
        showControls.stop()
    }
    function stopHiding(): void {
        hideControls.stop()
    }
    // Hidden at once, as hide() ends but with no fade: a picture opening
    // (the user, 2026-12-12: "Quando você abre uma foto, ainda aparecem os
    // controles do player"), where hide()'s second of fading showed them.
    function hideNow(): void {
        showControls.stop()
        hideControls.stop()
        seekBar.showSeeker.stop()
        seekBar.hideSeeker.stop()
        playbackBar.opacity = 0
        seekBar.opacity = 0
        controlsSurface.opacity = 0
        barShadow.opacity = 0
        playbackBar.anchors.bottomMargin = -playbackBar.height - seekBar.height
    }
    // The seek bar's own show and hide (UiMain's timing), through its id:
    // a lookup through the seeker alias can't compile to typed code.
    readonly property bool seekerShowing: seekBar.showSeeker.running
    readonly property bool seekerHiding: seekBar.hideSeeker.running
    function showSeeker(): void {
        seekBar.showSeeker.start()
    }
    function hideSeeker(): void {
        seekBar.hideSeeker.start()
    }
    function stopShowingSeeker(): void {
        seekBar.showSeeker.stop()
    }
    function stopHidingSeeker(): void {
        seekBar.hideSeeker.stop()
    }

    signal playlistTapped()
    signal menuTapped()
    signal fullScreenTapped()
    signal playTapped()
    // A middle button skipped: the controls stay up a while longer.
    signal poked()

    // The video darkened under the controls lying over it (YouTube's), so
    // the buttons in its middle read on any frame. It takes no touch. Only
    // under the bar, portrait or landscape: the floating panel's shadow sets
    // it apart instead (the user, 2026-11-20: "deixa o véu nos controles
    // fixos").
    Rectangle {
        x: root.videoFrame.x
        y: root.videoFrame.y
        width: root.videoFrame.width
        height: root.videoFrame.height
        visible: root.overVideo && !root.floating && !root.showingImage
                 && root.player.hasVideo
        color: Colors.playerColor
        opacity: 0.4 * seekBar.opacity
    }

    ControlsSurface {
        id: controlsSurface
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: root.barSide
        anchors.rightMargin: root.barSide
        anchors.top: seekBar.opacity ? seekBar.top : playbackBar.top
        floating: root.floating
        fullScreen: root.videoFrame.fullScreen
        transform: Translate { y: -root.barLift }
    }

    Image {
        id: barShadow
        visible: !root.floating
        source: `../icons/Shadow.png`
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
    }

    PlaybackSeekControl {
        id: seekBar
        // As wide as the video's frame, inside the floating panel's rounded
        // corners.
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.videoFrame.x + root.barSide + (root.floating ? 14 : 0)
        anchors.rightMargin: root.width - root.videoFrame.x - root.videoFrame.width
                             + root.barSide + (root.floating ? 14 : 0)
        anchors.bottom: playbackBar.top
        transform: Translate { y: -root.barLift }
        mediaPlayer: root.player
        compact: root.compact
        seekable: !root.showingImage
        previewFrame: root.preview.frame
        onPreviewRequested: (ms) => root.preview.request(ms)
        onPreviewEnded: root.preview.clear()
    }

    PlaybackControl {
        id: playbackBar

        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.barSide
        anchors.rightMargin: root.barSide
        transform: Translate { y: -root.barLift }

        mediaPlayer: root.player
        compact: root.compact
        isPlaylistVisible: root.playlistOpen
        still: root.showingImage
        shuffle: root.playerSession.shuffle
        loopMode: root.playerSession.loopMode

        onPlayNextFile: root.playerSession.next()
        onPlayPreviousFile: root.playerSession.previous()
        onShuffleTapped: root.playerSession.shuffle = !root.playerSession.shuffle
        onLoopTapped: root.playerSession.cycleLoopMode()
        onPlaylistTapped: root.playlistTapped()
        onFullScreenTapped: root.fullScreenTapped()
        // The ☰ button: the file browser, a drawer from the left.
        onMenuTapped: root.menuTapped()
    }

    // Previous, play or pause and next in the video's middle while the
    // controls lie over it (YouTube's); above the gestures, so a tap on a
    // button stays its own and one beside them still reaches the video.
    CenterTransport {
        id: centerTransport

        x: root.videoFrame.x + (root.videoFrame.width - centerTransport.width) / 2
        y: root.videoFrame.y + (root.videoFrame.height - centerTransport.height) / 2
        opacity: seekBar.opacity
        visible: root.overVideo && !root.showingImage && root.player.hasVideo
                 && centerTransport.opacity > 0
        playing: root.player.playbackState === MediaPlayer.PlayingState
        canSkip: root.playerSession.queue !== null && root.playerSession.queue.count > 1
        onPlayTapped: root.playTapped()
        onPreviousTapped: {
            root.playerSession.previous()
            root.poked()
        }
        onNextTapped: {
            root.playerSession.next()
            root.poked()
        }
    }

    ParallelAnimation {
        id: hideControls

        NumberAnimation {
            targets: [playbackBar, seekBar, controlsSurface, barShadow]
            property: "opacity"
            to: 0
            duration: Config.controlsExitDuration
            easing: Config.controlsExitCurve
        }
        NumberAnimation {
            target: playbackBar
            property: "anchors.bottomMargin"
            to: -playbackBar.height - seekBar.height
            duration: Config.controlsExitDuration
            easing: Config.controlsExitCurve
        }
    }

    ParallelAnimation {
        id: showControls

        NumberAnimation {
            targets: [playbackBar, seekBar, barShadow]
            property: "opacity"
            to: 1
            duration: Config.controlsDuration
            easing: Config.controlsEnterCurve
        }
        // The surface's own opacity is inside it (ControlsSurface: the bar
        // 0.5, full screen and the floating panel 0.75): whole here.
        NumberAnimation {
            target: controlsSurface
            property: "opacity"
            to: 1
            duration: Config.controlsDuration
            easing: Config.controlsEnterCurve
        }
        NumberAnimation {
            target: playbackBar
            property: "anchors.bottomMargin"
            to: 0
            duration: Config.controlsDuration
            easing: Config.controlsEnterCurve
        }
    }
}
