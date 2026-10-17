// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick

// A band along a side of the screen that pulls a drawer out with the finger,
// at the finger's speed (the user's request, 2026-10-17). Let go past a third
// of the way, or with a flick, and it opens; else it slides back. The drawer
// has open, width, dragOpen (0 to 1 while pulled, -1 otherwise) and dragging,
// as FileBrowserPanel and PlaylistInfo do.
Item {
    id: root

    // FileBrowserPanel or PlaylistInfo: no common type, so var.
    required property var drawer
    // From the left edge, else from the right one.
    property bool fromLeft: true
    // Before it opens: the other overlays close.
    signal opening()

    property real velocity: 0  // px/s outwards, kept for the release.

    DragHandler {
        target: null
        yAxis.enabled: false
        dragThreshold: 4

        onActiveChanged: {
            const drawer = root.drawer
            if (active) {
                root.opening()
                drawer.dragging = true
                drawer.dragOpen = 0
                return
            }
            const shown = drawer.dragOpen
            drawer.dragging = false
            drawer.open = shown > 0.35 || root.velocity > 600
            drawer.dragOpen = -1
        }
        onActiveTranslationChanged: {
            if (!active) {
                return
            }
            const dx = root.fromLeft ? activeTranslation.x : -activeTranslation.x
            root.velocity = root.fromLeft ? centroid.velocity.x : -centroid.velocity.x
            root.drawer.dragOpen = Math.max(0, Math.min(1, dx / Math.max(1, root.drawer.width)))
        }
    }
}
