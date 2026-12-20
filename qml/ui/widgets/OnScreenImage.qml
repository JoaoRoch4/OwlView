// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config
import io.qt.filenameprovider

// A thumbnail asked for only while it is inside the window or
// Config.thumbScreensAhead screens from it, above or below (a third since
// 2026-12-20: "carrega menos thumbnail ... só 1/4 de página ou 1/3") (the user, 2026-12-14: "carrega só as thumbs
// visiveis", then "Aumenta a quantidade de thumbs carregadas carregar de uma
// vez só atrapalha"), as SceneThumbnail's: the lines a list keeps ready
// further (its cacheBuffer) ask for nothing, and one scrolled further
// before its picture came gives the request up
// (ThumbService then drops the work). A picture that came stays;
// MemoryCare frees memory. For the plain pictures (the home screen's list
// lines, the downloads); a frame with scenes is a SceneThumbnail.
Image {
    id: root

    // What to show; empty while there is none.
    required property url picture
    // Inside the window or the screens ahead of it, as the last look saw it.
    property bool onScreen: false
    // The picture came for this address: it stays off screen too, while
    // keep.
    property bool kept: false
    // Off: a picture that came is let go again once it is further than
    // screensAhead screens (the one-column feed's originals, 2026-12-15:
    // whole files, too big to hold).
    property bool keep: true
    // How many screens from the window still count as on screen.
    property real screensAhead: Config.thumbScreensAhead
    // Without keep: how far a picture that came may go before it is let go,
    // further than screensAhead so a scroll back and forth past the edge
    // doesn't decode it over and over (a comic's strips, 2026-12-20: "toma
    // cuidado pro app também não ficar carregando thumbnail o tempo todo").
    property real keptScreens: root.screensAhead

    // Whether any of it is inside the window or screensAhead screens from
    // it, each way.
    function insideWindow(): bool {
        return root.within(root.screensAhead)
    }

    // Whether any of it is inside the window or screens screens from it,
    // each way.
    // Its parent's visibility, not its own: callers hide the picture until
    // it is ready.
    function within(screens: real): bool {
        const content = root.Window.contentItem
        if (content === null || root.parent === null || !root.parent.visible
                || root.width <= 0 || root.height <= 0)
            return false
        const corner = root.mapToItem(content, 0, 0)
        const across = content.width * screens
        const down = content.height * screens
        return corner.x < content.width + across && corner.x + root.width > -across
               && corner.y < content.height + down && corner.y + root.height > -down
    }

    source: root.onScreen || (root.kept && root.keep) ? root.picture : ""
    asynchronous: true
    // The thumbnails' pages come with their levels (KTX2): reduced
    // smoothly to the frame's size
    mipmap: true
    onStatusChanged: {
        if (status === Image.Ready)
            root.kept = true
    }
    // A new address drops the old request; where the line is, the timer
    // looks. Not here: a list sets the address while it makes the line,
    // before it puts it in its place (still at the top of the list, so a
    // line of the screen kept ready below would ask too).
    onPictureChanged: {
        root.kept = false
        root.onScreen = false
    }

    // Until the picture comes: a scroll moves no line by itself, so it
    // looks where it is every ThumbCheckPaceAnim's wait, and at once when it
    // starts (by then the list has put the line in its place).
    Timer {
        id: look

        readonly property ThumbCheckPaceAnim anim: ThumbCheckPaceAnim {}

        interval: look.anim.waitDuration
        repeat: true
        triggeredOnStart: true
        running: (!root.kept || !root.keep) && root.picture.toString() !== ""
        onTriggered: {
            const inside = root.within(root.kept ? root.keptScreens : root.screensAhead)
            // Let go (keep off): asked anew only screensAhead away.
            if (!inside && !root.keep)
                root.kept = false
            root.onScreen = inside
        }
    }
}
