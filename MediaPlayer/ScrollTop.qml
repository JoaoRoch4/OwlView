// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// Brings a list back to its top, smoothly (the user's request, 2026-11-20:
// a tap on the tab already on show, on Home's rail and in the drawers).
// The top is past the list's top margin (Home's top line floats there).
NumberAnimation {
    id: root

    required property Flickable view
    // Its timing (Animations: ScrollAnim).
    readonly property ScrollAnim anim: ScrollAnim {}

    property: "contentY"
    duration: root.anim.duration
    easing: root.anim.enterCurve

    function run(): void {
        root.view.cancelFlick()
        root.target = root.view
        root.to = root.view.originY - root.view.topMargin
        root.restart()
    }
}
