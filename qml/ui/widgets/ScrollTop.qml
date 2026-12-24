// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// Brings a list back to its top, smoothly (the user's request, 2026-11-20:
// a tap on the tab already on show, on Home's rail and in the drawers).
// The top is past the list's top margin (Home's top line floats there), and
// moves on the way: the line, hidden while scrolled down, comes back with
// the list going up. So the top is asked for at each step; the one of the
// start left the list 56 px short, its first row under the line (2026-12-24).
NumberAnimation {
    id: root

    required property Flickable view
    // Its timing (Animations: ScrollAnim).
    readonly property ScrollAnim anim: ScrollAnim {}
    property real start: 0
    // How far from start to the top, 0 to 1.
    property real along: 0

    target: root
    property: "along"
    from: 0
    to: 1
    duration: root.anim.duration
    easing: root.anim.enterCurve

    function run(): void {
        root.view.cancelFlick()
        root.start = root.view.contentY
        root.restart()
    }

    onAlongChanged: {
        const top = root.view.originY - root.view.topMargin
        root.view.contentY = root.start + (top - root.start) * root.along
    }
}
