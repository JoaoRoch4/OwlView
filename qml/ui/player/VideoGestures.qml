// The Image Board Helper's video gestures (its installVideoGestures and
// installModalSwipe, same times and distances): hold for 2x while the finger
// stays down; a tap (once no second tap follows) is passed on with whether it
// was in the centre third, for Main.qml to show the controls or play/pause;
// a double tap on the left or right third jumps seekStep seconds, in the
// centre it toggles full screen; a quick swipe sideways plays the next or
// previous file, up and down are passed on (the controls, YouTube's way,
// the user's request of 2026-11-15). A slower drag sideways seeks
// (the user's request, 2026-10-17): scrubSecondsPerWidth for the video's whole
// width. Zoomed in by a pinch (PinchZoom, 2026-10-18), a drag moves the
// picture instead (panned) and a double tap anywhere zooms back out; a
// picture in full screen zooms in on a double tap (zoomOnDoubleTap). Main.qml
// acts on the signals.

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

Item {
    id: root

    property int seekStep: 5
    // The bottom strip left to the player's own controls, when they cover it.
    property real controlsBand: 0
    property bool playing: false
    property bool held: false
    property real scrubSecondsPerWidth: 90
    // Something a slow drag sideways seeks in: not a picture.
    property bool seeks: true
    // The strip of what is around (StageStrip): it scrolls up and down, or
    // sideways, where a video's slow drag still seeks. The drags the other
    // way, and all with it off, or null: the swipes below.
    property StageStrip strip: null
    // Zoomed in (PinchZoom): drags move the picture, not the video along.
    property bool zoomed: false
    // A picture in full screen: a double tap anywhere zooms in where it fell
    // (the user, 2026-12-16: "duplo clique em tela cheia amplia a imagem"),
    // in place of seeking or leaving full screen.
    property bool zoomOnDoubleTap: false
    // A finger is on it.
    readonly property alias touched: area.pressed

    // centre: the tap was in the middle third.
    signal singleTapped(bool centre)
    signal centreDoubleTapped()
    signal seekRequested(int seconds)
    signal swipedNext()
    signal swipedPrevious()
    signal swipedUp()
    signal swipedDown()
    // A still finger on a paused video (or a picture): Main.qml opens its menu.
    signal heldWhilePaused(real x, real y)
    // A drag sideways, seconds from where it began: while it moves, and done.
    signal scrubbed(real seconds)
    signal scrubFinished(real seconds)
    // Zoomed in: a drag moved the picture by (dx, dy); a double tap.
    signal panned(real dx, real dy)
    signal zoomResetRequested()
    // Not zoomed, zoomOnDoubleTap: a double tap at (x, y).
    signal zoomInRequested(real x, real y)

    function showBadge(text: string, sticky: bool) {
        badgeIcon.source = ""
        badgeLabel.text = text
        badge.visible = true
        if (sticky) {
            badgeTimer.stop()
        } else {
            badgeTimer.restart()
        }
    }

    // An icon (icons/<name>.svg: "play", "pause") in the middle of the video
    // for a moment: the SVG alone, small, with its shadow (the user's
    // AutorTodo: "botões do meio da tela: apenas um SVG transparente bem
    // pequeno, com sombra").
    function showIcon(name: string) {
        badgeIcon.source = "../icons/" + name + ".svg"
        badge.visible = true
        badgeTimer.restart()
    }

    // Every time below: how long a finger stays or moves for each gesture.
    readonly property GestureAnim anim: GestureAnim {}

    QtObject {
        id: press

        property bool active: false
        property real x: 0
        property real y: 0
        property double time: 0
        property int side: 0  // -1 left third, 0 centre, 1 right third
        // A drag sideways that seeks: past 20 px and the anim's scrubDelay,
        // so a quick swipe still moves to the next file.
        property bool scrubbing: false
        property real scrubSeconds: 0
        property int firstTapSide: 0
        // Where the finger was last, for a pan.
        property real lastX: 0
        property real lastY: 0
        property bool panning: false
        property bool scrolling: false
        // It stopped a running strip: no tap.
        property bool caught: false
    }

    Timer {
        id: holdTimer
        // 2× while playing at once; the menu of a paused video only after a
        // longer hold.
        interval: root.playing ? root.anim.holdDuration : Math.round(Preferences.holdSeconds * 1000)
        onTriggered: {
            if (!root.playing) {
                // Its release is neither a tap nor a swipe.
                press.active = false
                root.heldWhilePaused(press.x, press.y)
                return
            }
            root.held = true
            root.showBadge("2×", true)
        }
    }

    // A first tap waits this long to see whether a second one follows.
    Timer {
        id: tapTimer
        interval: root.anim.doubleTapWindow
        onTriggered: root.singleTapped(press.firstTapSide === 0)
    }

    Timer {
        id: badgeTimer
        interval: root.anim.waitDuration
        onTriggered: badge.visible = false
    }

    MouseArea {
        id: area

        anchors.fill: parent

        onPressed: (mouse) => {
            if (mouse.y > height - root.controlsBand) {
                mouse.accepted = false
                return
            }
            press.active = true
            press.x = mouse.x
            press.y = mouse.y
            press.lastX = mouse.x
            press.lastY = mouse.y
            press.panning = false
            press.scrolling = false
            press.caught = root.strip !== null && root.strip.settling
            if (press.caught)
                root.strip.halt()
            press.time = Date.now()
            press.side = mouse.x > width * 0.65 ? 1 : mouse.x < width * 0.35 ? -1 : 0
            holdTimer.restart()
        }

        onPositionChanged: (mouse) => {
            if (!press.active || root.held) {
                return
            }
            const dx = mouse.x - press.x
            const dy = mouse.y - press.y
            if (Math.hypot(dx, dy) > 10) {
                holdTimer.stop()  // a swipe, not a hold
            }
            if (root.zoomed) {  // the picture follows the finger
                if (press.panning || Math.hypot(dx, dy) > 10) {
                    press.panning = true
                    root.panned(mouse.x - press.lastX, mouse.y - press.lastY)
                    press.lastX = mouse.x
                    press.lastY = mouse.y
                }
                return
            }
            if (!press.scrubbing && root.strip !== null
                    && root.strip.drag(dx, dy, Date.now() - press.time)) {
                holdTimer.stop()
                press.scrolling = true
                return
            }
            if (!press.scrubbing && root.seeks && Math.abs(dx) > 20 && Math.abs(dx) > Math.abs(dy) * 1.5
                    && Date.now() - press.time > root.anim.scrubDelay) {
                press.scrubbing = true
            }
            if (press.scrubbing) {
                press.scrubSeconds = dx / width * root.scrubSecondsPerWidth
                root.scrubbed(press.scrubSeconds)
            }
        }

        onCanceled: {
            // A second finger (a pinch) takes the touch over, among others.
            holdTimer.stop()
            press.active = false
            press.panning = false
            if (press.scrolling) {
                press.scrolling = false
                root.strip.release(root.anim.swipeDuration * 10)  // Not a fling.
            } else if (press.caught) {
                press.caught = false
                root.strip.arrive()
            }
            if (press.scrubbing) {
                press.scrubbing = false
                root.scrubFinished(press.scrubSeconds)
            }
            if (root.held) {
                root.held = false
                badge.visible = false
            }
        }

        onReleased: (mouse) => {
            if (!press.active) {
                return
            }
            press.active = false
            holdTimer.stop()
            if (press.scrolling) {
                press.scrolling = false
                root.strip.release(Date.now() - press.time)
                return
            }
            if (press.caught) {
                press.caught = false
                root.strip.arrive()
                return
            }
            if (press.scrubbing) {  // a seek: neither a tap nor a swipe
                press.scrubbing = false
                root.scrubFinished(press.scrubSeconds)
                return
            }
            if (root.held) {  // the end of a 2x hold is neither a tap nor a swipe
                root.held = false
                badge.visible = false
                return
            }
            if (press.panning) {  // a move of the zoomed picture
                press.panning = false
                return
            }
            const dx = mouse.x - press.x
            const dy = mouse.y - press.y
            const elapsed = Date.now() - press.time
            if (Math.hypot(dx, dy) >= 10) {
                if (elapsed < root.anim.swipeDuration) {
                    if (Math.abs(dx) > 60 && Math.abs(dx) > Math.abs(dy) * 1.5) {
                        dx < 0 ? root.swipedNext() : root.swipedPrevious()
                    } else if (dy > 90 && dy > Math.abs(dx) * 1.5) {
                        root.swipedDown()
                    } else if (dy < -90 && -dy > Math.abs(dx) * 1.5) {
                        root.swipedUp()
                    }
                }
                return
            }
            if (elapsed >= root.anim.tapDuration) {
                return
            }
            if (tapTimer.running) {
                tapTimer.stop()
                if (root.zoomed) {
                    root.zoomResetRequested()
                } else if (root.zoomOnDoubleTap) {
                    root.zoomInRequested(mouse.x, mouse.y)
                } else if (!press.side && !press.firstTapSide) {
                    root.centreDoubleTapped()
                } else if (press.side && press.side === press.firstTapSide) {
                    root.seekRequested(press.side * root.seekStep)
                    root.showBadge(press.side > 0 ? "+%1s".arg(root.seekStep)
                                                  : "−%1s".arg(root.seekStep), false)
                }
                return
            }
            press.firstTapSide = press.side
            tapTimer.start()
        }
    }

    Rectangle {
        id: badge

        anchors.horizontalCenter: parent.horizontalCenter
        y: badgeIcon.visible ? (parent.height - height) / 2 : parent.height * 0.15
        width: (badgeIcon.visible ? badgeIcon.width : badgeLabel.implicitWidth) + 32
        height: badgeLabel.implicitHeight + 16
        radius: height / 2
        color: badgeIcon.visible ? "transparent" : Qt.rgba(0, 0, 0, 0.6)
        visible: false

        Label {
            id: badgeLabel

            // Its text follows a drag (seek, 2×): out of accessibility, as
            // the seek bar (PlaybackSeekControl).
            Accessible.ignored: true
            anchors.centerIn: parent
            visible: !badgeIcon.visible
            color: GestureText.color
            font: GestureText.font
        }

        ShadowedIcon {
            id: badgeIcon

            objectName: "badgeIcon"
            anchors.centerIn: parent
            visible: source.toString() !== ""
            size: 28
        }
    }
}
