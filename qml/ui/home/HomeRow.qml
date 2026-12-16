// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import Config
import io.qt.filenameprovider

// A row of For you (README §0): its title, then its tiles side by side,
// scrolled sideways. Hidden while it has none.
Column {
    id: root

    property string title
    required property list<homeItem> items
    property real tileWidth: 200

    // The scenes a held video's picture shows (Main.qml's ScenePreview).
    property ScenePreview preview: null

    signal chosen(url source)
    // Held: the item menu, for source (named name), at (x, y) of item.
    signal held(url source, string name, Item item, real x, real y)

    visible: items.length > 0
    spacing: 12

    SectionLabel {
        x: 16
        text: root.title
    }

    ListView {
        // RailSwipe leaves a finger on it to the row.
        objectName: "sidewaysRow"
        width: root.width
        height: Config.homeTileHeight(root.tileWidth, 14)
        orientation: ListView.Horizontal
        spacing: 12
        leftMargin: 16
        rightMargin: 16
        boundsBehavior: Flickable.DragAndOvershootBounds
        flickDeceleration: Config.flickDeceleration
        maximumFlickVelocity: Config.flickVelocity
        model: root.items

        delegate: HomeTile {
            id: tile

            required property homeItem modelData

            width: root.tileWidth
            item: modelData
            preview: root.preview
            onTapped: root.chosen(modelData.source)
            onHeld: (x, y) => root.held(tile.modelData.source, tile.modelData.name, tile, x, y)
        }
    }
}
