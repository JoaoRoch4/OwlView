// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import io.qt.filenameprovider

// A home screen list of media in the view HomeFeed says: the Image Board
// Helper's masonry (HomeMasonry) for Masonry, One column and Two columns,
// tiles in columns (HomeGrid)
// for Double row, lines for List. The same stream, top line and lead in
// each; switching view starts it again at the top.
Item {
    id: root

    required property HomeFeed feed
    required property HomeStream stream
    // Double row's tiles across, and List's columns of lines.
    property int columns: 2
    property int lineColumns: 1
    property string title
    property string emptyText
    property Component lead: null

    // The scenes a held video's picture shows (Main.qml's ScenePreview).
    property ScenePreview preview: null
    // Room kept free at the top: Home's top line floats over it (2026-11-20).
    property real topInset: 0
    // The tallest a whole picture gets in One column and Two columns
    // (HomeScreen.fitHeight: the screen's own height, on any phone).
    property real fitHeight: 0
    // Each change: back to the top (HomeGrid, HomeMasonry).
    property int toTopCount: 0

    // From the list inside (HomeGrid, HomeMasonry): Home's top line.
    signal pulledDown()
    // Where the list is from its top, as it scrolls: Home's top line
    // comes back when it goes up (IdleHide.follow).
    signal scrolled(real y)

    signal chosen(url source)
    // Held: the item menu, for source (named name), at (x, y) of item.
    signal held(url source, string name, Item item, real x, real y)

    // Back to where it was (Back, HomeScreen.reopen): the list inside.
    function scrollTo(y: real): void {
        const wall = list.item as HomeMasonry
        if (wall !== null) {
            wall.scrollTo(y)
            return
        }
        const tiles = list.item as HomeGrid
        if (tiles !== null)
            tiles.scrollTo(y)
    }

    Loader {
        id: list

        anchors.fill: parent
        sourceComponent: root.feed.masonry ? masonry : grid
    }

    Component {
        id: masonry

        HomeMasonry {
            objectName: "mediaList"
            feed: root.feed
            stream: root.stream
            title: root.title
            emptyText: root.emptyText
            lead: root.lead
            // The column count chosen, or as many as fit (Auto).
            fixedColumns: root.feed.masonryColumns
            fitHeight: root.fitHeight
            preview: root.preview
            topInset: root.topInset
            toTopCount: root.toTopCount
            onPulledDown: root.pulledDown()
            onScrolled: (y) => root.scrolled(y)
            onChosen: (source) => root.chosen(source)
            onHeld: (source, name, item, x, y) => root.held(source, name, item, x, y)
        }
    }

    Component {
        id: grid

        HomeGrid {
            objectName: "mediaList"
            feed: root.feed
            stream: root.stream
            // Square: as many of 110 dp or more as fit (12 dp between).
            columns: root.feed.view === TileLayout.List ? root.lineColumns
                   : root.feed.view === TileLayout.Square ? Math.max(1, Math.floor((root.width - 20) / 122))
                                                          : root.columns
            lines: root.feed.view === TileLayout.List
            square: root.feed.view === TileLayout.Square
            title: root.title
            emptyText: root.emptyText
            lead: root.lead
            preview: root.preview
            topInset: root.topInset
            toTopCount: root.toTopCount
            onPulledDown: root.pulledDown()
            onScrolled: (y) => root.scrolled(y)
            onChosen: (source) => root.chosen(source)
            onHeld: (source, name, item, x, y) => root.held(source, name, item, x, y)
        }
    }
}
