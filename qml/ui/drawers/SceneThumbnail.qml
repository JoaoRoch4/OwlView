// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtMultimedia
import MediaControls
import Config
import io.qt.filenameprovider

// A file's thumbnail with the Image Board Helper's scene preview: while a
// finger holds it, it shows the scenes ScenePreview (C++) steps through, with
// a bar for the place in the video and the time. Lifting the finger brings
// the thumbnail back. In Play mode (ScenePreview.playing, the default since
// 2026-11-16) the video itself plays there instead, muted unless Settings
// say otherwise (Preferences.previewSound): MediaCodec decodes it and its
// frames go to the scene graph as textures (OpenGL ES), with no copy through
// the CPU. While it plays, sliding the held finger moves the video, the
// Image Board Helper's rub (PreviewRub, C++): from where the slide starts,
// rubArea's right edge is the video's end and its left edge the start. The
// place the finger leaves it at is kept (ScenePreview.keepPlace): played
// soon after, the video starts there, with a way back to where it was.
Rectangle {
    id: root

    required property url source
    // The thumbnail; empty while there is none.
    required property url thumbnail
    // None: no scenes (the downloads).
    property ScenePreview preview: null
    // Shown while there is no thumbnail, at iconSize.
    property url icon
    property int iconSize: 48
    // The file's, written on the icon.
    property string extension
    // Only a video has scenes; the others leave the hold to their row.
    property bool previewEnabled: true
    // What covers the frame's bottom (a tile's name bar): the preview's
    // progress line goes right above it, or it would be hidden there.
    property real barInset: 0
    // How the thumbnail fills the frame: cropped (the drawers' frames have
    // its shape already), or whole inside it (a list line's 64 × 40).
    property int fillMode: Image.PreserveAspectCrop
    // What a rub spans, its edges the video's ends: the card (a list line
    // passes itself, wider than its 64 dp picture).
    property Item rubArea: root
    // A rub went on since the finger came down: its place is kept on lift.
    property bool rubbed: false
    readonly property bool previewing: preview !== null && preview.source.toString() !== ""
                                       && preview.source.toString() === source.toString()

    // The picture is on show (the icon stands in until then, and for good
    // when there is none).
    readonly property bool ready: picture.status === Image.Ready
    // The level of ThumbService's pages that covers the frame's pixels: few
    // sizes, so QML's pixmap cache keeps one picture per level, not one per
    // frame width. A frame whose width follows the picture sets it from its
    // own size, or the two would chase each other.
    property int level: root.levelFor(Math.max(width, height))

    function levelFor(side: real): int {
        return ThumbLevel.forPixels(side * Screen.devicePixelRatio)
    }

    // While the picture loads, whether ThumbService was told the frame is on
    // screen: those are made first, top to bottom, and the frames a list
    // keeps ready off screen (its cacheBuffer) after them, as the Image Board
    // Helper only mounts a card's cover once it is seen (the user's request
    // of 2026-11-18; they were made from the bottom up).
    property bool raised: false
    // Only a frame inside the window or Config.thumbScreensAhead screens
    // from it, above or below (a third since 2026-12-20: "carrega menos
    // thumbnail ... só 1/4 de página ou 1/3"), asks for its picture (the user, 2026-12-14: "carrega só as thumbs
    // visiveis", then "Aumenta a quantidade de thumbs carregadas carregar de
    // uma vez só atrapalha": a scroll finds them ready, not all coming at
    // once). The frames a list keeps ready further (its cacheBuffer) ask for
    // nothing, and one scrolled further before its picture came gives the
    // request up (ThumbService then drops the work). The ones on screen go
    // first (raised). A picture that came stays; MemoryCare frees memory.
    property bool onScreen: false
    // The picture came for this thumbnail: it stays off screen too.
    property bool kept: false

    // Whether any of the frame is inside the window grown by margin
    // windows each way (0: the window itself).
    function insideWindow(margin: real): bool {
        const content = root.Window.contentItem
        if (content === null || !root.visible || root.width <= 0 || root.height <= 0)
            return false
        const corner = root.mapToItem(content, 0, 0)
        const across = content.width * margin
        const down = content.height * margin
        return corner.x < content.width + across && corner.x + root.width > -across
               && corner.y < content.height + down && corner.y + root.height > -down
    }

    // Tells ThumbService when the frame comes on screen or leaves it, and
    // asks for the picture only while it is on screen.
    function checkScreen(): void {
        const inside = root.insideWindow(0)
        const shown = picture.status === Image.Loading && inside
        if (shown !== root.raised) {
            root.raised = shown
            if (shown)
                ThumbLevel.raise(root.thumbnail)
            else
                ThumbLevel.lower(root.thumbnail)
        }
        // Lowered first: a frame that left gives its request up after.
        root.onScreen = root.insideWindow(Config.thumbScreensAhead)
    }

    // A new thumbnail drops the old request; where the frame is, the timer
    // looks. Not here: a list sets the thumbnail while it makes the frame,
    // before it puts it in its place (still at the top of the list, so a
    // frame of the screen kept ready below would ask too).
    onThumbnailChanged: {
        root.kept = false
        root.onScreen = false
    }

    color: Config.frameColor
    clip: true

    // Until the picture comes: a scroll moves no frame by itself, so the
    // frame looks where it is every ThumbCheckPaceAnim's wait (to ask for
    // its picture once on screen, or to give the request up once off it).
    Timer {
        id: screenCheck

        readonly property ThumbCheckPaceAnim anim: ThumbCheckPaceAnim {}

        interval: screenCheck.anim.waitDuration
        repeat: true
        triggeredOnStart: true
        running: !root.kept && root.thumbnail.toString() !== ""
        onTriggered: root.checkScreen()
    }

    FileIcon {
        anchors.centerIn: parent
        visible: !root.ready
        size: root.iconSize
        source: root.icon
        extension: root.extension
    }

    readonly property bool playingPreview: root.previewing && root.preview.playing
    // The video playing in the frame while held (Play mode), if any.
    readonly property PlayingPreview played: player.item as PlayingPreview
    // The played preview's place (where a rub took it, while one does) and
    // time; the scenes' come from C++.
    readonly property real playedPosition: rub.active ? rub.target
                                                      : played !== null ? played.position : 0
    readonly property real shownPosition: playingPreview && played !== null
                                          ? (played.duration > 0 ? root.playedPosition / played.duration : 0)
                                          : root.previewing ? root.preview.position : 0
    readonly property string shownTime: playingPreview && played !== null
                                        ? (played.duration > 0
                                           ? TimeText.clock(root.playedPosition) + " / "
                                             + TimeText.clock(played.duration)
                                           : "")
                                        : root.previewing ? root.preview.time : ""

    // The video itself; heard only with Settings' "Hold preview with sound"
    // (no audio output otherwise: nothing is decoded for it).
    component PlayingPreview: Item {
        id: playing

        objectName: "playingPreview"
        property alias source: media.source
        // Where it starts: where the last rub on this video left it
        // (ScenePreview.placeOf), 0 for the start.
        property real startAt: 0
        // What it shows, for ScenePreview.stopOn().
        readonly property Item picture: output
        // A frame came: before it there is nothing to keep, and what the
        // last hold left stays.
        readonly property bool shows: output.sourceRect.width > 0
        readonly property real position: media.position
        readonly property real duration: media.duration

        // A rub's (PreviewRub's signals).
        function seek(ms: real): void {
            media.position = ms
        }
        function pause(): void {
            media.pause()
        }
        function resume(): void {
            media.play()
        }

        AudioOutput {
            id: sound
        }

        MediaPlayer {
            id: media

            // startAt applied (once).
            property bool placed: false

            videoOutput: output
            // Never in privacy mode, whatever Settings say (UiMain's player
            // neither).
            audioOutput: Preferences.previewSound && !Preferences.blurThumbs ? sound : null
            loops: MediaPlayer.Infinite
            Component.onCompleted: play()
            // A position set before the media loads is lost: once it can
            // seek, the first time.
            onSeekableChanged: {
                if (media.seekable && !media.placed && playing.startAt > 0) {
                    media.placed = true
                    media.position = playing.startAt
                }
            }
        }

        VideoOutput {
            id: output

            anchors.fill: parent
            fillMode: VideoOutput.PreserveAspectCrop
        }
    }

    Component {
        id: playingPreview

        PlayingPreview {
            source: root.source
            startAt: root.preview !== null ? Math.max(0, root.preview.placeOf(root.source)) : 0
        }
    }

    // Every picture the frame shows, one over the other, blurred together by
    // `blur on`; the preview's line, time and controls stay sharp over them.
    ThumbBlur {
        anchors.fill: parent

        Image {
            id: picture

            anchors.fill: parent
            source: root.onScreen || root.kept ? root.thumbnail : ""
            sourceSize.width: root.level
            sourceSize.height: root.level
            fillMode: root.fillMode
            asynchronous: true
            // The page's levels (KTX2): read at the frame's size, never flickering
            mipmap: true
            visible: status === Image.Ready
            // Made, or gone: nothing left to raise (a new request is a new one).
            onStatusChanged: {
                if (status !== Image.Loading)
                    root.raised = false
                if (status === Image.Ready)
                    root.kept = true
            }
        }

        // What the video showed when the finger lifted, for the minute its place
        // is kept, as the Image Board Helper's cover (the user: "Eu quero um
        // comportamento mais parecido com o que o IBH faz"); held again, it
        // stands there until the video plays on. No sourceSize: the picture is
        // the frame's size already, and only so does Qt find it.
        Image {
            id: lifted

            objectName: "liftedFrame"
            anchors.fill: parent
            source: root.preview !== null && root.preview.places >= 0
                    ? root.preview.liftedFrame(root.source) : ""
            fillMode: root.fillMode
            visible: status === Image.Ready
        }

        // Only while held: the player and its decoder go with the finger.
        Loader {
            id: player

            anchors.fill: parent
            active: root.playingPreview
            sourceComponent: playingPreview
        }

        Image {
            anchors.fill: parent
            // Small JPEGs from the disk: loaded at once, so no blank between scenes.
            source: root.previewing && !root.preview.playing ? root.preview.frame : ""
            fillMode: Image.PreserveAspectCrop
            visible: root.previewing && status === Image.Ready
        }
    }

    Rectangle {
        visible: root.previewing
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.barInset
        width: parent.width * root.shownPosition
        height: 3
        color: Config.highlightColor
    }

    Rectangle {
        visible: root.previewing && timeLabel.text !== ""
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 4
        width: timeLabel.implicitWidth + 8
        height: timeLabel.implicitHeight + 2
        radius: 3
        color: Qt.rgba(0, 0, 0, 0.7)

        Label {
            id: timeLabel

            Accessible.ignored: true
            anchors.centerIn: parent
            text: root.shownTime
            color: DurationText.color
            font: DurationText.font
        }
    }

    // Where the next hold plays on from, in ms; -1: from the start.
    readonly property real resumesAt: root.preview !== null && root.preview.places >= 0
                                      && !root.previewing ? root.preview.placeOf(root.source) : -1

    // One of the played thumbnail's controls: an icon, and the words beside it.
    component FrameChip: AbstractButton {
        id: chip

        property url picture

        padding: 0
        implicitWidth: Math.max(28, chipRow.implicitWidth + 12)
        implicitHeight: 24

        contentItem: Item {
            Row {
                id: chipRow

                anchors.centerIn: parent
                spacing: 4

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    source: chip.picture
                    size: 14
                    tint: "transparent"
                }

                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: chip.text !== ""
                    text: chip.text
                    color: DurationText.color
                    font: DurationText.font
                }
            }
        }
        background: Rectangle {
            radius: 3
            color: Qt.rgba(18 / 255, 18 / 255, 18 / 255, 0.7)
        }
    }

    // The played thumbnail's controls, left on it for the minute its place is
    // kept (the user: "Adicionar controles no player da thumbnail"; the Image
    // Board Helper's 🔊 and ⏮): a tap on one is no tap on the tile. One above
    // the other: the other corner has the video's length.
    Column {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 4
        anchors.bottomMargin: 4 + root.barInset
        spacing: 4
        visible: root.resumesAt >= 0

        // The next hold with its sound or muted: Settings' own switch, so
        // every thumbnail's. A list line's small picture has no room for it.
        // In privacy mode it shows muted and can't be switched: the previews
        // have no sound there.
        FrameChip {
            objectName: "holdSound"
            visible: root.height - root.barInset >= 80
            enabled: !Preferences.blurThumbs
            picture: Preferences.previewSound && !Preferences.blurThumbs ? "../icons/speaker-high.svg"
                                                                         : "../icons/speaker-slash.svg"
            Accessible.name: Preferences.previewSound ? qsTr("Mute the previews")
                                                      : qsTr("Previews with sound")
            onClicked: Preferences.previewSound = !Preferences.previewSound
        }

        // The way back to the start, with the place's time: a tap drops it.
        FrameChip {
            objectName: "holdFromStart"
            picture: "../icons/rotate-ccw.svg"
            text: TimeText.clock(root.resumesAt)
            Accessible.name: qsTr("Preview from the start")
            onClicked: root.preview.forgetPlace(root.source)
        }
    }

    // The finger lifted, or taken by a list: the preview ends, unless the
    // rub holds the finger (it took over from this TapHandler).
    // Where the rub has the video now, in ms; -1 when it doesn't play.
    function rubPlace(): real {
        if (rub.active)
            return rub.target
        return root.played !== null ? root.played.position : -1
    }

    // x (in this frame) from rubArea's left edge.
    function rubX(x: real): real {
        return root.mapToItem(root.rubArea, x, 0).x
    }

    function fingerGone(): void {
        if (!root.previewing || rubDrag.active)
            return
        // Held again soon, it goes on from here.
        if (root.played !== null)
            root.preview.liftedAt(root.source, root.played.position)
        root.endPreview()
    }

    // The preview ends; a playing one leaves its last picture here.
    function endPreview(): void {
        if (root.played !== null && root.played.shows)
            root.preview.stopOn(root.played.picture)
        else
            root.preview.stop()
    }

    // Moves the playing preview where the finger slides it (the Image Board
    // Helper's rub): paused while the finger moves, on the exact frame and
    // playing again once it rests.
    PreviewRub {
        id: rub

        objectName: "previewRub"
        span: root.rubArea.width
        duration: root.played !== null ? root.played.duration : 0
        position: root.played !== null ? root.played.position : 0
        onBegun: {
            root.rubbed = true
            if (root.played !== null)
                root.played.pause()
        }
        onSeekRequested: (ms) => {
            if (root.played !== null)
                root.played.seek(ms)
        }
        onRested: (ms) => {
            if (root.played === null)
                return
            root.played.seek(ms)
            root.played.resume()
        }
        onLifted: (ms) => {
            if (root.played !== null)
                root.played.seek(ms)
        }
    }

    TapHandler {
        id: hold

        enabled: root.previewEnabled && root.preview !== null
        readonly property RubAnim anim: RubAnim {}

        // A still finger for RubAnim's hold (ms; the threshold is in s).
        longPressThreshold: hold.anim.holdDuration / 1000
        onLongPressed: {
            root.rubbed = false
            rub.press(root.rubX(point.position.x))
            root.preview.start(root.source)
        }
        onPressedChanged: {
            if (!pressed)
                Qt.callLater(root.fingerGone)
        }
        onCanceled: Qt.callLater(root.fingerGone)
    }

    // The held finger once the video plays: inert until then (a threshold no
    // finger reaches leaves a drag to the list around; Qt refuses one past
    // 32767 and falls back to its own), then it takes the
    // finger for the rub and keeps it (no takeover: a list doesn't scroll
    // from under it, a row of thumbnails sideways included).
    DragHandler {
        id: rubDrag

        objectName: "rubDrag"
        target: null
        enabled: root.previewEnabled && root.preview !== null
        dragThreshold: root.playingPreview ? 6 : 30000
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onCentroidChanged: {
            if (active)
                rub.move(root.rubX(centroid.position.x))
        }
        onActiveChanged: {
            if (active)
                return
            // The place the rub left the video at, for the player.
            const place = root.rubPlace()
            if (root.rubbed && place >= 0 && root.preview !== null)
                root.preview.keepPlace(root.source, place)
            root.rubbed = false
            rub.lift()
            if (root.previewing)
                root.endPreview()
        }
    }

    // A frame the list drops mid-hold (a drawer closing) gives the preview,
    // and with it ThumbService's decoder, back.
    Component.onDestruction: {
        if (root.previewing) {
            root.preview.stop()
        }
    }
}
