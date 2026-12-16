// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import io.qt.filenameprovider

// The home rail's swipe, over the whole home screen (the user's request,
// 2026-11-19): a finger sideways anywhere pulls the rail a step left (open,
// folded, hidden) or right, at the finger's speed (HomeRail.endPull: past
// 0.35 of a step, or a flick). Only passive grabs until the swipe starts,
// so the taps and the lists below get the finger as before. It leaves the
// finger alone over a sideways row (objectName "sidewaysRow", For you's),
// which scrolls instead, and while a held thumbnail previews (blocked),
// where sliding moves the video. Any finger down tells the rail
// (touching): it doesn't hide meanwhile.
Item {
    id: root

    required property HomeRail rail
    // Where the sideways rows are looked for (not this, nor the rail).
    required property Item content
    // A thumbnail held: its preview has the finger.
    property bool blocked: false
    // The finger came down on a sideways row.
    property bool sideways: false
    // px/s, the last the finger had, for the release.
    property real velocity: 0

    PointHandler {
        target: null
        onActiveChanged: {
            root.rail.touching = active
            if (!active) {
                root.sideways = false
                return
            }
            root.sideways = HitTest.named(root.content, point.scenePosition, "sidewaysRow")
        }
    }

    DragHandler {
        target: null
        yAxis.enabled: false
        enabled: !root.blocked && !root.sideways
        onActiveChanged: {
            if (active)
                root.rail.beginPull()
            else
                root.rail.endPull(root.velocity)
        }
        onActiveTranslationChanged: {
            if (!active)
                return
            root.velocity = centroid.velocity.x
            root.rail.pull(activeTranslation.x)
        }
    }
}
