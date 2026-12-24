// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// An animated picture (a GIF, an animated WebP) as the player shows it: a tap
// in the middle holds it still and lets it go again (toggle(), as a video's).
// Another picture moves from the start.
AnimatedImage {
    id: root

    objectName: "movingPicture"
    fillMode: Image.PreserveAspectFit
    asynchronous: true
    onSourceChanged: root.paused = false

    // Holds it or lets it go: the icon to flash, "pause" or "play".
    function toggle(): string {
        root.paused = !root.paused
        return root.paused ? "pause" : "play"
    }
}
