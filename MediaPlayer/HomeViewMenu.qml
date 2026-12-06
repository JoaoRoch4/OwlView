// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// The home screen's tile size (HomeFeed.view, kept), as the drawers' view
// button's menu: Masonry the Image Board Helper's columns of whole pictures,
// One column the same in one column, Two columns in two (upright only, the
// user's request, 2026-12-05), Double row two tiles, List lines.
// For the side rail and the lists' top bars (HomeListBar).
SmoothMenu {
    id: root

    required property HomeFeed feed

    // Lucide's icon for a view, as the drawers' view button shows it.
    function iconFor(mode: int): url {
        return Qt.resolvedUrl(mode === TileLayout.Double ? "icons/grid-2x2.svg"
                            : mode === TileLayout.List ? "icons/list.svg"
                            : mode === TileLayout.Single ? "icons/square.svg"
                            : mode === TileLayout.Two ? "icons/columns-2.svg"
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
    // Only upright: on its side the masonry already holds many columns.
    MenuItem {
        objectName: "twoColumnsItem"
        text: qsTr("Two columns")
        icon.source: root.iconFor(TileLayout.Two)
        visible: root.feed.upright
        height: visible ? implicitHeight : 0
        checkable: true
        checked: root.feed.view === TileLayout.Two
        onTriggered: root.feed.view = TileLayout.Two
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
