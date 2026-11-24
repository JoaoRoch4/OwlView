// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider
import Config

// A drawer's header that goes when the finger has been away a moment (the
// user's request, 2026-11-19, as the home rail): hideAfter ms (1000) after the
// last touch it slides out (shown 1 → 0), unless something holds it (the
// search open); wake() brings it back, as a pull down at the top of the list
// does. The count starts with the first touch, not when the drawer opens:
// the header shows long enough to be read.
Item {
    id: root

    // A finger on the drawer (a passive PointHandler there).
    property bool touching: false
    // Something keeps the header meanwhile.
    property bool held: false
    // A second, as the home rail (the user's choice, 2026-11-20).
    property int hideAfter: barSlide.anim.waitDuration
    property bool hidden: false
    // 1 shown, 0 gone; for the header's height and opacity.
    property real shown: hidden ? 0 : 1

    // Brought back by a pull down at the list's top: it stays until the
    // list is scrolled down again (2026-11-20: hiding a second after the
    // pull's finger lifted, it looked as if the pull did nothing).
    property bool pinned: false

    // Shown again; the count waits for the next touch.
    function wake(): void {
        idle.stop()
        root.hidden = false
    }

    // A pull down at the top: shown, and kept.
    function reveal(): void {
        root.pinned = true
        root.wake()
    }

    // Where the list is (its contentY from its top), as it scrolls: up by
    // backAfter px since it last turned brings the header back and keeps it
    // (the AutorTodo's bug of 2026-11-20: "não volta mais nem com gesto de
    // descer"; a pull at the very top only, which a quick flick could miss,
    // was the only way back), down again past the top's 48 px lets it go.
    property real backAfter: 32
    property real lastY: 0
    // Where the scroll last changed direction.
    property real turnY: 0
    property bool goingDown: true

    function follow(contentTop: real): void {
        // From the list's first row, never above it: a header floating over
        // the list (its topMargin) puts a list at rest at -margin, and a
        // follow() from 0 to there read as a scroll up and pinned the header
        // as the drawer opened (2026-11-23, tst_ui_drawer: it never went).
        const y = Math.max(0, contentTop)
        const down = y > root.lastY
        if (y !== root.lastY && down !== root.goingDown) {
            root.turnY = root.lastY
            root.goingDown = down
        }
        root.lastY = y
        if (!down && root.turnY - y > root.backAfter)
            root.reveal()
        else if (down && y > 48 && y - root.turnY > root.backAfter / 2)
            root.unpin()
    }

    // The list scrolled down from its top: the count may start again.
    function unpin(): void {
        if (!root.pinned)
            return
        root.pinned = false
        root.rest()
    }

    function rest(): void {
        if (!root.hidden && !root.touching && !root.held && !root.pinned)
            idle.restart()
        else
            idle.stop()
    }

    // Coming back it eases out; going it gathers speed (easing-exit), and
    // what goes with it (its glass, its shadow) follows the same curve.
    Behavior on shown {
        NumberAnimation {
            id: barSlide

            // BarAnim (Animations): coming back is entering.
            readonly property BarAnim anim: BarAnim {}

            duration: barSlide.anim.durationFor(!root.hidden)
            easing: barSlide.anim.curveFor(!root.hidden)
        }
    }

    onTouchingChanged: {
        if (root.touching)
            idle.stop()
        else
            root.rest()
    }
    onHeldChanged: {
        if (root.held)
            root.wake()
        else
            root.rest()
    }

    Timer {
        id: idle

        interval: root.hideAfter
        onTriggered: {
            if (!root.touching && !root.held && !root.pinned)
                root.hidden = true
        }
    }
}
