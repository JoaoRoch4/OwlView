// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// Pinch to zoom the video or the picture on show (the user's request,
// 2026-10-18): two fingers scale it about the point between them, up to
// maxScale, and move it as they move; the mouse wheel zooms about the pointer
// (the Termux:X11 build). It only holds the zoom: Main.qml's video item takes
// zoom, offsetX and offsetY as a transform (scaled about its top left, then
// moved), and VideoGestures moves it with one finger (pan) and resets it with
// a double tap once zoomed. The zoomed content always covers the frame: no gap
// opens at its edges.
// Not zoomed, two fingers together up or down don't move anything: they are
// passed on (slid), for the screen's brightness (the user, 2026-12-23: "usa
// 2 dedos para cima ou para baixo, aí ele ajusta o brilho"). Which of the two
// it is, the first thing they clearly do says, until they lift.
Item {
    id: root

    property real maxScale: 6
    property real zoom: 1
    property real offsetX: 0
    property real offsetY: 0
    readonly property bool zoomed: zoom > 1.01
    // Two fingers are on it.
    readonly property bool pinching: pinch.active

    // Two fingers together up or down: how far they are above where that
    // began, in heights of this item (below it, negative).
    signal slideStarted()
    signal slid(real heights)

    function clamp() {
        offsetX = Math.min(0, Math.max(width - width * zoom, offsetX))
        offsetY = Math.min(0, Math.max(height - height * zoom, offsetY))
    }

    // To newZoom, the content point under (x, y) staying there.
    function zoomAt(newZoom: real, x: real, y: real) {
        const next = Math.max(1, Math.min(maxScale, newZoom))
        offsetX = x - (x - offsetX) * next / zoom
        offsetY = y - (y - offsetY) * next / zoom
        zoom = next
        clamp()
    }

    function pan(dx: real, dy: real) {
        offsetX += dx
        offsetY += dy
        clamp()
    }

    function reset() {
        zoom = 1
        offsetX = 0
        offsetY = 0
    }

    onWidthChanged: clamp()
    onHeightChanged: clamp()

    PinchHandler {
        id: pinch

        // Where the pinch began: the content point under the fingers then
        // stays under them.
        property real startZoom: 1
        property real startX: 0
        property real startY: 0
        property point startCentroid
        // The fingers' scale where the zoom began.
        property real startScale: 1
        property bool zooming: false
        property bool sliding: false

        // What the fingers are doing, once it is clear; whether it is.
        function decide(): bool {
            if (zooming || sliding) {
                return true
            }
            const dx = centroid.position.x - startCentroid.x
            const dy = centroid.position.y - startCentroid.y
            if (startZoom > 1.01 || Math.abs(activeScale - 1) > 0.12) {
                zooming = true
                startScale = activeScale
            } else if (Math.abs(dy) > 24 && Math.abs(dy) > Math.abs(dx) * 1.5) {
                sliding = true
                root.slideStarted()
            } else {
                return false
            }
            // From here on: no jump for what it took to tell.
            startCentroid = centroid.position
            return true
        }

        function follow() {
            if (!active || !decide()) {
                return
            }
            const c = centroid.position
            if (sliding) {
                root.slid((startCentroid.y - c.y) / Math.max(1, root.height))
                return
            }
            const next = Math.max(1, Math.min(root.maxScale, startZoom * activeScale / startScale))
            root.offsetX = c.x - (startCentroid.x - startX) * next / startZoom
            root.offsetY = c.y - (startCentroid.y - startY) * next / startZoom
            root.zoom = next
            root.clamp()
        }

        target: null
        rotationAxis.enabled: false
        onActiveChanged: {
            if (active) {
                startZoom = root.zoom
                startX = root.offsetX
                startY = root.offsetY
                startCentroid = centroid.position
                startScale = 1
                zooming = false
                sliding = false
                return
            }
            if (root.zoom < 1.05) {
                root.reset()  // Nearly back: all the way.
            }
        }
        onActiveScaleChanged: follow()
        onCentroidChanged: follow()
    }

    WheelHandler {
        target: null
        onWheel: (event) => root.zoomAt(root.zoom * (event.angleDelta.y > 0 ? 1.15 : 1 / 1.15),
                                        point.position.x, point.position.y)
    }
}
