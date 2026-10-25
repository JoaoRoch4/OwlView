// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import io.qt.filenameprovider

// A home screen list of media in the view HomeFeed says: the Image Board
// Helper's masonry (HomeMasonry) for Masonry, tiles in columns (HomeGrid)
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

    signal chosen(url source)

    Loader {
        anchors.fill: parent
        sourceComponent: root.feed.view === TileLayout.Masonry
                         || root.feed.view === TileLayout.Single ? masonry : grid
    }

    Component {
        id: masonry

        HomeMasonry {
            feed: root.feed
            stream: root.stream
            title: root.title
            emptyText: root.emptyText
            lead: root.lead
            // One column: wider than any screen, so one column fits.
            minColumnWidth: root.feed.view === TileLayout.Single ? 100000 : 140
            onChosen: (source) => root.chosen(source)
        }
    }

    Component {
        id: grid

        HomeGrid {
            feed: root.feed
            stream: root.stream
            columns: root.feed.view === TileLayout.List ? root.lineColumns : root.columns
            lines: root.feed.view === TileLayout.List
            title: root.title
            emptyText: root.emptyText
            lead: root.lead
            onChosen: (source) => root.chosen(source)
        }
    }
}
