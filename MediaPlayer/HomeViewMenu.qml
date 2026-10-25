// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// The home screen's tile size (HomeFeed.view, kept), as the drawers' view
// button's menu: Masonry the Image Board Helper's columns of whole pictures,
// One column the same in one column, Double row two tiles, List lines.
// For the side rail and the lists' top bars (HomeListBar).
SmoothMenu {
    id: root

    required property HomeFeed feed

    // Lucide's icon for a view, as the drawers' view button shows it.
    function iconFor(mode: int): url {
        return Qt.resolvedUrl(mode === TileLayout.Double ? "icons/grid-2x2.svg"
                            : mode === TileLayout.List ? "icons/list.svg"
                            : mode === TileLayout.Single ? "icons/square.svg"
                                                         : "icons/masonry.svg")
    }

    MenuItem {
        text: qsTr("Masonry")
        icon.source: root.iconFor(TileLayout.Masonry)
        checkable: true
        checked: root.feed.view === TileLayout.Masonry
        onTriggered: root.feed.view = TileLayout.Masonry
    }
    MenuItem {
        text: qsTr("One column")
        icon.source: root.iconFor(TileLayout.Single)
        checkable: true
        checked: root.feed.view === TileLayout.Single
        onTriggered: root.feed.view = TileLayout.Single
    }
    MenuItem {
        text: qsTr("Double row")
        icon.source: root.iconFor(TileLayout.Double)
        checkable: true
        checked: root.feed.view === TileLayout.Double
        onTriggered: root.feed.view = TileLayout.Double
    }
    MenuItem {
        text: qsTr("List")
        icon.source: root.iconFor(TileLayout.List)
        checkable: true
        checked: root.feed.view === TileLayout.List
        onTriggered: root.feed.view = TileLayout.List
    }
}
