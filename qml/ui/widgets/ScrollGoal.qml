// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// Takes a list back to where it was (Back, BackStack: the user's request
// of 2026-12-16, "voltar no mosaico naquela foto ainda, na posição daquela
// foto"): y is from the list's top, as its scrolled(y) reports it
// (contentY - originY). A list that pages (stream) grows a page at a time
// until it reaches y, or until it has no more; a finger on it first wins.
QtObject {
    id: root

    required property Flickable view
    // The pages the list grows by; null for a list that has them all.
    property HomeStream stream: null
    // Where it still has to go; NaN once there.
    property real goal: NaN

    function go(y: real): void {
        root.goal = y
        root.reach()
    }

    // To the very end, every page of a list that pages brought first.
    function goToEnd(): void {
        root.go(Number.MAX_SAFE_INTEGER)
    }

    // As far toward the goal as the list is long; done there, or at its
    // end when no page is left. The view's own paging (more(), near its
    // end) brings the next page, and the new height comes back here.
    function reach(): void {
        if (isNaN(root.goal))
            return
        const view = root.view
        const top = view.originY - view.topMargin
        const end = Math.max(top, view.originY + view.contentHeight + view.bottomMargin - view.height)
        const target = view.originY + root.goal
        // Asked before moving: near the end the move itself brings the last
        // page (the view's more()), and its height is still to come.
        const growing = root.stream !== null && root.stream.hasMore
        view.contentY = Math.max(top, Math.min(target, end))
        if (target <= end || !growing)
            root.goal = NaN
    }

    readonly property Connections watch: Connections {
        target: root.view

        // Later, not inside the new height's own change: moving the list
        // there lays a masonry out again, which changes the height.
        function onContentHeightChanged(): void {
            if (!isNaN(root.goal))
                Qt.callLater(root.reach)
        }

        function onMovementStarted(): void {
            root.goal = NaN
        }
    }
}
