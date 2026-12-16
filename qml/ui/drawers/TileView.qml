// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import Config
import io.qt.filenameprovider

// A drawer's list of items laid out by TileLayout (C++): one ListView
// delegate per row, so only the rows on screen exist. A row is frames side by
// side, one List line, or a folder's header; the drawer gives the delegate
// for each (tileDelegate, lineDelegate, headerDelegate), which gets the
// source model's roles of its item plus tileWidth, tileHeight, sourceRow and
// showDuration.
ListView {
    id: view

    required property TileLayout layout
    property Component tileDelegate
    property Component lineDelegate
    property Component headerDelegate
    // The source row whose line is being dragged (reordering): its row is
    // drawn over the others.
    property int raisedSourceRow: -1
    // Back where it was when its drawer opens again (the layout empties
    // while the drawer is closed: TileLayout.active), in this run. Off for a
    // list that places itself by item (topScrolled, showSourceRow: the
    // playlist and the file browser, which keep it across runs).
    property bool restoresScroll: true
    property real keptY: 0
    property bool restoring: false

    // The user stopped scrolling: the source row now at the top, for a
    // drawer to keep where it stands (by item, not pixels: rows not drawn
    // yet only have estimated heights).
    signal topScrolled(int sourceRow)

    // Back to the top, smoothly (a tap on the tab already on show).
    function toTop(): void {
        scrollTop.run()
    }

    ScrollTop {
        id: scrollTop

        view: view
    }

    // The source row of the first item at the top, below a header floating
    // over the list (topMargin); -1 while empty.
    function topSourceRow(): int {
        const top = Math.max(contentY + topMargin, originY)
        let row = indexAt(width / 2, top + 1)
        // A point in the gap between two rows hits neither: the next one.
        if (row < 0)
            row = indexAt(width / 2, top + spacing + 2)
        return row >= 0 ? layout.firstOf(row) : -1
    }

    // The list's first row at the top, clear of a header floating over it:
    // positionViewAtBeginning() puts contentY at 0 whatever the topMargin,
    // the first row under the header (2026-11-23, tst_ui_drawer: a playlist
    // with no kept place opened on its second row).
    function showTop(): void {
        positionViewAtBeginning()
        contentY = originY - topMargin
    }

    // The row holding sourceRow's item at the top; false if there is none.
    function showSourceRow(sourceRow: int): bool {
        const row = layout.rowOf(sourceRow)
        if (row < 0)
            return false
        positionViewAtIndex(row, ListView.Beginning)
        // Clear of a header floating over the list: Beginning puts the row
        // at the view's top edge, under it.
        const item = itemAtIndex(row)
        if (item !== null && item.y < contentY + topMargin)
            contentY = Math.max(item.y - topMargin, originY - topMargin)
        return true
    }

    onMovementEnded: {
        if (layout.active && count > 0)
            topScrolled(topSourceRow())
    }

    // A list resting at its top stays at its top as a header floating over
    // it (topMargin) comes, grows or goes: a Flickable keeps contentY when
    // its margin changes, so a drawer placed at the top before its header
    // was measured opened with its first row under the header (2026-11-23,
    // tst_ui_drawer: contentY 0 under a topMargin of 84).
    property real lastTopMargin: 0
    onTopMarginChanged: {
        if (!moving && contentY <= originY - lastTopMargin + 0.5)
            contentY = originY - topMargin
        lastTopMargin = topMargin
    }

    onContentYChanged: {
        if (layout.active && count > 0 && !restoring)
            keptY = contentY
    }

    Connections {
        target: view.layout

        function onActiveChanged() {
            view.restoring = view.layout.active && view.restoresScroll
        }
        function onLaidOut() {
            if (!view.restoring)
                return
            // Still restoring while it moves: a list laid out short at first
            // must not make the clamped place the kept one.
            view.contentY = Math.max(0, Math.min(view.keptY, view.contentHeight - view.height))
            view.restoring = false
        }
    }

    clip: true
    spacing: layout.gap
    model: layout
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity
    // Config.thumbScreensAhead screens ahead: rows are cheap until their
    // pictures load, and those load that far ahead (SceneThumbnail).
    cacheBuffer: height * Config.thumbScreensAhead

    delegate: Item {
        id: row

        required property int kind
        required property int rowHeight
        required property int indent
        required property int first
        required property TileRow tiles

        width: view.width
        height: tilesRow.height
        z: view.raisedSourceRow >= 0 && view.raisedSourceRow === row.first ? 2 : 0

        Row {
            id: tilesRow

            x: row.indent
            width: view.width - row.indent
            spacing: view.layout.gap

            Repeater {
                model: row.tiles
                delegate: row.kind === TileLayout.Tiles ? view.tileDelegate
                        : row.kind === TileLayout.Line ? view.lineDelegate
                                                       : view.headerDelegate
            }
        }
    }
}
