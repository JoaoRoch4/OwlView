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
    // while the drawer is closed: TileLayout.active). Off for a list that
    // places itself (the playlist centers the entry playing).
    property bool restoresScroll: true
    property real keptY: 0
    property bool restoring: false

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
            view.restoring = false
            view.contentY = Math.max(0, Math.min(view.keptY, view.contentHeight - view.height))
        }
    }

    clip: true
    spacing: layout.gap
    model: layout
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity
    // A few screens ahead: rows are cheap until their pictures load.
    cacheBuffer: height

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
