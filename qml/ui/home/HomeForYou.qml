// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The home screen's For you (README §0), from HomeFeed: Continue watching and
// Recently added as rows, Recommended in the view of the top line (masonry,
// one column, tiles 2 across (4 in landscape) or lines),
// then every medium on the phone (HomeFeed.allMedia), endless, in the
// Image Board Helper's masonry or in tiles (HomeMediaView): a page more
// as it is scrolled, in the order and at the tile size of its top line (the
// user's request, 2026-10-25). With nothing yet, a spinner while the folders
// are walked, then "Browse storage" (no "All files access", or no media).
HomeMediaView {
    id: root

    property bool landscape: false
    readonly property bool empty: root.feed.continueWatching.length === 0
                                  && root.feed.recentlyAdded.length === 0
                                  && root.feed.recommended.length === 0

    signal browse()

    stream: root.feed.allMedia
    title: qsTr("All media · %1").arg(root.feed.allMedia.total)
    lead: Component {
        Column {
            width: root.width
            topPadding: 4
            spacing: 24

            HomeRow {
                width: parent.width
                title: qsTr("Continue watching")
                items: root.feed.continueWatching
                tileWidth: root.landscape ? 220 : 200
                preview: root.preview
                onChosen: (source) => root.chosen(source)
                onHeld: (source, name, item, x, y) => root.held(source, name, item, x, y)
            }

            HomeRow {
                width: parent.width
                title: qsTr("Recently added")
                items: root.feed.recentlyAdded
                tileWidth: root.landscape ? 180 : 150
                preview: root.preview
                onChosen: (source) => root.chosen(source)
                onHeld: (source, name, item, x, y) => root.held(source, name, item, x, y)
            }

            Column {
                x: 16
                width: parent.width - 32
                spacing: 12
                visible: root.feed.recommended.length > 0

                SectionLabel {
                    text: qsTr("Recommended")
                }

                // In the view the top line says (the user's request,
                // 2026-10-25: "masonry 1 coluna no for you"), as All media.
                // The masonry from one edge of the screen to the other (the
                // user, 2026-12-16: "sem barra na lateral").
                Loader {
                    x: root.feed.masonry ? -16 : 0
                    width: root.feed.masonry ? root.width : parent.width
                    sourceComponent: root.feed.view === TileLayout.List ? recommendedLines
                                   : root.feed.masonry ? recommendedMasonry
                                                       : recommendedTiles
                }
            }

            BusyIndicator {
                x: (parent.width - width) / 2
                visible: root.empty && root.feed.scanning
                running: visible
            }

            HomeBrowseRow {
                width: parent.width
                visible: root.empty && !root.feed.scanning
                onClicked: root.browse()
            }
        }
    }

    // Masonry, One column and Two columns: whole pictures, laid out by MasonryLayout
    // (its few tiles all near the top, so all on screen).
    Component {
        id: recommendedMasonry

        Item {
            id: masonry

            height: layout.contentHeight

            MasonryLayout {
                id: layout

                model: root.feed.recommendedStream
                width: masonry.width
                // One column 1, Two columns 2 (whole, edge to edge),
                // Masonry as many of 140 as fit.
                minColumnWidth: 140
                fixedColumns: root.feed.masonryColumns
                gap: 6
                viewportY: 0
                viewportHeight: 100000  // All of it.
            }

            Repeater {
                model: layout

                delegate: HomeMasonryTile {
                    id: tile

                    required property real tileX
                    required property real tileY
                    required property real tileWidth
                    required property real tileHeight

                    x: tileX
                    y: tileY
                    width: tileWidth
                    height: tileHeight
                    showName: root.feed.names
                    bare: root.feed.bare
                    preview: root.preview
                    onTapped: root.chosen(tile.item.source)
                    onHeld: (x, y) => root.held(tile.item.source, tile.item.name, tile, x, y)
                }
            }
        }
    }

    // Double row: 16:9 tiles with their names, 2 across (4 on its side);
    // Square: cropped squares, as many of 110 dp or more as fit.
    Component {
        id: recommendedTiles

        Grid {
            id: grid

            readonly property bool square: root.feed.view === TileLayout.Square

            columns: grid.square ? Math.max(1, Math.floor((grid.width + 12) / 122))
                                 : root.landscape ? 4 : 2
            columnSpacing: 12
            rowSpacing: grid.square ? 12 : 16

            Repeater {
                model: root.feed.recommended

                delegate: HomeTile {
                    id: gridTile

                    required property homeItem modelData

                    width: (grid.width - grid.columnSpacing * (grid.columns - 1)) / grid.columns
                    item: modelData
                    square: grid.square
                    bare: root.feed.bare
                    preview: root.preview
                    onTapped: root.chosen(modelData.source)
                    onHeld: (x, y) => root.held(gridTile.modelData.source, gridTile.modelData.name, gridTile, x, y)
                }
            }
        }
    }

    // List: a line each.
    Component {
        id: recommendedLines

        Column {
            id: lines

            Repeater {
                model: root.feed.recommended

                delegate: HomeLine {
                    id: line

                    required property homeItem modelData

                    width: lines.width
                    item: modelData
                    onTapped: root.chosen(modelData.source)
                    onHeld: (x, y) => root.held(line.modelData.source, line.modelData.name, line, x, y)
                }
            }
        }
    }
}
