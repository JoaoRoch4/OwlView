// The Image Board Helper's video gestures (its installVideoGestures and
// installModalSwipe, same times and distances): hold for 2x while the finger
// stays down; a tap shows the controls or plays/pauses once no second tap
// follows; a double tap on the left or right third jumps seekStep seconds, in
// the centre it toggles full screen; a quick swipe sideways plays the next or
// previous file, and down leaves full screen. Main.qml acts on the signals.

import QtQuick
import QtQuick.Controls.Material

Item {
    id: root

    property int seekStep: 5
    // The bottom strip left to the player's own controls, when they cover it.
    property real controlsBand: 0
    property bool playing: false
    property bool held: false

    signal singleTapped()
    signal centreDoubleTapped()
    signal seekRequested(int seconds)
    signal swipedNext()
    signal swipedPrevious()
    signal swipedDown()

    function showBadge(text: string, sticky: bool) {
        badgeLabel.text = text
        badge.visible = true
        if (sticky) {
            badgeTimer.stop()
        } else {
            badgeTimer.restart()
        }
    }

    QtObject {
        id: press

        property bool active: false
        property real x: 0
        property real y: 0
        property double time: 0
        property int side: 0  // -1 left third, 0 centre, 1 right third
        property int firstTapSide: 0
    }

    Timer {
        id: holdTimer
        interval: 400
        onTriggered: {
            if (!root.playing) {
                return
            }
            root.held = true
            root.showBadge("2×", true)
        }
    }

    // A first tap waits this long to see whether a second one follows.
    Timer {
        id: tapTimer
        interval: 300
        onTriggered: root.singleTapped()
    }

    Timer {
        id: badgeTimer
        interval: 700
        onTriggered: badge.visible = false
    }

    MouseArea {
        anchors.fill: parent

        onPressed: (mouse) => {
            if (mouse.y > height - root.controlsBand) {
                mouse.accepted = false
                return
            }
            press.active = true
            press.x = mouse.x
            press.y = mouse.y
            press.time = Date.now()
            press.side = mouse.x > width * 0.65 ? 1 : mouse.x < width * 0.35 ? -1 : 0
            holdTimer.restart()
        }

        onPositionChanged: (mouse) => {
            if (press.active && !root.held
                    && Math.hypot(mouse.x - press.x, mouse.y - press.y) > 10) {
                holdTimer.stop()  // a swipe, not a hold
            }
        }

        onCanceled: {
            holdTimer.stop()
            press.active = false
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
            if (root.held) {  // the end of a 2x hold is neither a tap nor a swipe
                root.held = false
                badge.visible = false
                return
            }
            const dx = mouse.x - press.x
            const dy = mouse.y - press.y
            const elapsed = Date.now() - press.time
            if (Math.hypot(dx, dy) >= 10) {
                if (elapsed < 600) {
                    if (Math.abs(dx) > 60 && Math.abs(dx) > Math.abs(dy) * 1.5) {
                        dx < 0 ? root.swipedNext() : root.swipedPrevious()
                    } else if (dy > 90 && dy > Math.abs(dx) * 1.5) {
                        root.swipedDown()
                    }
                }
                return
            }
            if (elapsed >= 250) {
                return
            }
            if (tapTimer.running) {
                tapTimer.stop()
                if (!press.side && !press.firstTapSide) {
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
        anchors.top: parent.top
        anchors.topMargin: parent.height * 0.15
        width: badgeLabel.implicitWidth + 32
        height: badgeLabel.implicitHeight + 16
        radius: height / 2
        color: Qt.rgba(0, 0, 0, 0.6)
        visible: false

        Label {
            id: badgeLabel
            anchors.centerIn: parent
            color: "white"
            font.pixelSize: 22
            font.bold: true
        }
    }
}
