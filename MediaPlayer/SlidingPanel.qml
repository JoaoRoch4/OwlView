// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// A drawer from a side of the screen (the file browser, the playlist): what
// EdgeDrag pulls out with the finger, typed so its bindings compile.
Rectangle {
    property bool open: false
    // 0 shown, 1 out of the screen.
    // A pull from the screen's edge (EdgeDrag): how far the finger has it
    // out, 0 to 1, while it moves; -1 otherwise.
    property real dragOpen: -1
    property bool dragging: false
    property real slideOut: dragOpen >= 0 ? 1 - dragOpen : open ? 0 : 1
}
