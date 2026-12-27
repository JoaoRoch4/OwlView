// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// Under the whole player: a mouse that moves over it brings the controls
// (moved), as on a desktop. A finger that drags is no such mouse, though Qt
// makes its moves a pointer's hover too: the endless scrolling had the
// controls come and go at each of its drags (the user, 2026-12-26: "Olha como
// tá horrível o Infinite Scroll"). A finger's own ways are VideoGestures'.
MouseArea {
    id: root

    // A finger is on the gestures over it (VideoGestures.touched).
    required property bool touched

    signal moved()

    hoverEnabled: true
    onPositionChanged: {
        if (!root.touched)
            root.moved()
    }
}
