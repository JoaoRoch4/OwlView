// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// A drawer's list of items laid out by TileLayout (C++): one ListView
// delegate per row, so only the rows on screen exist. A row is frames side by
// side, one List line, or a folder's header; the drawer gives the delegate
// for each (tileDelegate, lineDelegate, headerDelegate), which gets the
// source model's roles of its item plus tileWidth, tileHeight, sourceRow and
// showDuration.
//
// In the Masonry view the list is the Home's masonry (MasonryLayout, the
// user, 2026-12-16: "cria uma classe universal para o mosaico e aplica em
// tudo"): one ListView delegate as tall as the columns, holding only the
// tiles near the screen, each made by the same tileDelegate and
// headerDelegate. On a list the user orders (a playlist), holding a tile
// (hold()) and dragging moves it; the masonry does the moving and asks the
// list.
ListView {
    id: view

    required property TileLayout layout
    property Component tileDelegate
    property Component lineDelegate
    property Component headerDelegate
    // The source row whose line is being dragged (reordering): its row is
    // drawn over the others.
    property int raisedSourceRow: -1
    // The Masonry view: the masonry's one delegate instead of the rows.
    readonly property bool masonry: layout.mode === TileLayout.Masonry
    // A folder's band in the masonry: FolderRow's height.
    property real headerHeight: layout.feed ? 64 : 40
    // The tile held still (a hold let go without a drag): the drawer opens
    // its menu (stillHeld).
    property Item heldItem: null
    property real heldX: 0
    property real heldY: 0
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
    // A hold on a tile of a list the user orders, let go without moving:
    // what a hold elsewhere does (the item menu) for heldItem at (x, y).
    signal stillHeld(real x, real y)

    // A tile held (item at (x, y) of it): in the masonry of a list the user
    // orders, a drag starts and true comes back; else false, and the drawer
    // does what a hold does.
    function hold(sourceRow: int, item: Item, x: real, y: real): bool {
        if (!view.masonry || !masonryLayout.beginDrag(sourceRow))
            return false
        view.heldItem = item
        view.heldX = x
        view.heldY = y
        return true
    }

    // The item of sourceRow in the middle of the list (the entry playing).
    function centerSourceRow(sourceRow: int): void {
        if (view.masonry) {
            const y = masonryLayout.yOf(sourceRow)
            if (y >= 0)
                contentY = Math.max(originY - topMargin,
                                    Math.min(y - (height - topMargin) / 2, contentHeight - height))
            return
        }
        const row = layout.rowOf(sourceRow)
        if (row >= 0)
            positionViewAtIndex(row, ListView.Center)
    }

    // A tile dragged holds the list still, as a line dragged by its handle.
    Connections {
        target: masonryLayout

        function onDragChanged() {
            view.raisedSourceRow = masonryLayout.draggedRow
        }
    }

    MasonryLayout {
        id: masonryLayout

        model: view.layout.model
        // Only in its view, and only while the drawer shows.
        active: view.masonry && view.layout.active
        width: view.width
        fixedColumns: view.layout.columns
        gap: view.layout.gap
        indent: view.layout.indent
        headerHeight: view.headerHeight
        viewportY: view.contentY - view.originY
        viewportHeight: view.height
    }

    // Back to the top, smoothly (a tap on the tab already on show).
    function toTop(): void {
        scrollTop.run()
    }

    ScrollBar.vertical: ListScrollBar {}

    ScrollTop {
        id: scrollTop

        view: view
    }

    ScrollEnds {
        objectName: "scrollEnds"
        view: view
        backdrop: view.contentItem
        onToTop: scrollTop.run()
        onToEnd: view.positionViewAtEnd()
    }

    // The source row of the first item at the top, below a header floating
    // over the list (topMargin); -1 while empty.
    function topSourceRow(): int {
        if (view.masonry)
            return masonryLayout.sourceRowAt(Math.max(contentY + topMargin - originY, 0))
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
        if (view.masonry) {
            const y = masonryLayout.yOf(sourceRow)
            if (y < 0)
                return false
            contentY = Math.max(originY + y - topMargin, originY - topMargin)
            return true
        }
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
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity
    // Config.listScreensKept screens each way: rows are cheap until their
    // pictures load (a third of a screen ahead, SceneThumbnail), and a
    // picture that came stays while its row is kept.
    cacheBuffer: height * Config.listScreensKept

    // The masonry is one delegate: the ListView only scrolls it. The model
    // and the delegate change together, through no model (showView()):
    // bound apart, the rows' delegate came before the rows, and was made on
    // the masonry's model, which has none of its roles (the phone's log,
    // 2026-12-20: "Cannot create delegate", "Required property rowHeight
    // was not initialized").
    onMasonryChanged: view.showView()
    onLayoutChanged: view.showView()
    Component.onCompleted: view.showView()

    function showView(): void {
        view.model = null
        view.delegate = view.masonry ? masonryDelegate : rowDelegate
        view.model = view.masonry ? 1 : view.layout
    }

    Component {
        id: masonryDelegate

        Item {
            id: columns

            width: view.width
            height: masonryLayout.contentHeight + 12

            // The finger of a drag: followed while a tile is held (a
            // passive grab, so the tile's own handlers and the list still
            // get it), let go ends the drag.
            property bool moved: false

            PointHandler {
                id: finger

                onActiveChanged: {
                    if (active || masonryLayout.draggedRow < 0)
                        return
                    if (columns.moved) {
                        masonryLayout.endDrag()
                    } else {
                        masonryLayout.cancelDrag()
                        view.stillHeld(view.heldX, view.heldY)
                    }
                    columns.moved = false
                    view.heldItem = null
                }
                onPointChanged: {
                    if (masonryLayout.draggedRow < 0)
                        return
                    const at = finger.point.position
                    const from = finger.point.pressPosition
                    if (!columns.moved && Math.abs(at.x - from.x) + Math.abs(at.y - from.y) < 12)
                        return
                    columns.moved = true
                    masonryLayout.dragTo(at.x, at.y)
                }
            }

            Repeater {
                model: masonryLayout

                delegate: Item {
                    id: place

                    required property real tileX
                    required property real tileY
                    required property real tileWidth
                    required property real tileHeight
                    required property int sourceRow
                    required property bool header
                    required property MasonryTile tile

                    readonly property bool dragged: masonryLayout.draggedRow === place.sourceRow
                                                    && columns.moved

                    // A dragged tile under the finger, over the others.
                    x: dragged ? finger.point.position.x - view.heldX : tileX
                    y: dragged ? finger.point.position.y - view.heldY : tileY
                    z: masonryLayout.draggedRow === place.sourceRow ? 2 : 0
                    width: tileWidth
                    height: tileHeight
                    scale: dragged ? 1.05 : 1
                    opacity: dragged ? 0.9 : 1

                    Behavior on x {
                        enabled: !place.dragged && masonryLayout.draggedRow >= 0
                        NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
                    }
                    Behavior on y {
                        enabled: !place.dragged && masonryLayout.draggedRow >= 0
                        NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
                    }

                    Repeater {
                        model: place.tile
                        delegate: place.header ? view.headerDelegate : view.tileDelegate
                    }
                }
            }
        }
    }

    Component {
        id: rowDelegate

        Item {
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
}
