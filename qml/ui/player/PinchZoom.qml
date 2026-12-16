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
Item {
    id: root

    property real maxScale: 6
    property real zoom: 1
    property real offsetX: 0
    property real offsetY: 0
    readonly property bool zoomed: zoom > 1.01
    // Two fingers are on it.
    readonly property bool pinching: pinch.active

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

        function follow() {
            if (!active) {
                return
            }
            const next = Math.max(1, Math.min(root.maxScale, startZoom * activeScale))
            const c = centroid.position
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
            } else if (root.zoom < 1.05) {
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
