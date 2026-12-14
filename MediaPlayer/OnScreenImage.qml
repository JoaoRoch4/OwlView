// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// A thumbnail asked for only while it is inside the window (the user,
// 2026-12-14: "carrega só as thumbs visiveis"), as SceneThumbnail's: the
// lines a list keeps ready off screen (its cacheBuffer) ask for nothing,
// and one scrolled away before its picture came gives the request up
// (ThumbService then drops the work). A picture that came stays;
// MemoryCare frees memory. For the plain pictures (the home screen's list
// lines, the downloads); a frame with scenes is a SceneThumbnail.
Image {
    id: root

    // What to show; empty while there is none.
    required property url picture
    // Inside the window, as the last look saw it.
    property bool onScreen: false
    // The picture came for this address: it stays off screen too.
    property bool kept: false

    // Whether any of it is inside the window. Its parent's visibility, not
    // its own: callers hide the picture until it is ready.
    function insideWindow(): bool {
        const content = root.Window.contentItem
        if (content === null || root.parent === null || !root.parent.visible
                || root.width <= 0 || root.height <= 0)
            return false
        const corner = root.mapToItem(content, 0, 0)
        return corner.x < content.width && corner.x + root.width > 0
               && corner.y < content.height && corner.y + root.height > 0
    }

    source: root.onScreen || root.kept ? root.picture : ""
    asynchronous: true
    onStatusChanged: {
        if (status === Image.Ready)
            root.kept = true
    }
    onPictureChanged: {
        root.kept = false
        root.onScreen = root.insideWindow()
    }

    // Until the picture comes: a scroll moves no line by itself, so it
    // looks where it is every ThumbCheckPaceAnim's wait.
    Timer {
        id: look

        readonly property ThumbCheckPaceAnim anim: ThumbCheckPaceAnim {}

        interval: look.anim.waitDuration
        repeat: true
        triggeredOnStart: true
        running: !root.kept && root.picture.toString() !== ""
        onTriggered: root.onScreen = root.insideWindow()
    }
}
