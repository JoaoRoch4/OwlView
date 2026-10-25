// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// Home screen tiles in columns under a title (README §0): an open folder's
// files (3 across, 5 in landscape) or what the search found (2, or 5).
GridView {
    id: root

    required property list<homeItem> items
    property int columns: 2
    property string title
    // Shown while there are none ("Nothing matches").
    property string emptyText

    readonly property real tileWidth: cellWidth - 12

    signal chosen(url source)

    model: root.items
    // Each cell keeps the 12 dp between columns on its right, so the last
    // one's reaches into the right margin.
    leftMargin: 16
    rightMargin: 4
    bottomMargin: 24
    cellWidth: Math.floor((width - 20) / columns)
    cellHeight: Config.homeTileHeight(tileWidth, 13) + 16
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity

    header: Column {
        width: root.width - 32
        topPadding: 4
        bottomPadding: 12
        spacing: 12

        SectionLabel {
            text: root.title
        }

        Label {
            visible: root.count === 0 && root.emptyText !== ""
            width: parent.width
            topPadding: 36
            bottomPadding: 48
            horizontalAlignment: Text.AlignHCenter
            text: root.emptyText
            color: Config.secondaryTextColor
            font.pixelSize: 15
        }
    }

    delegate: Item {
        id: cell

        required property homeItem modelData

        width: root.cellWidth
        height: root.cellHeight

        HomeTile {
            width: root.tileWidth
            item: cell.modelData
            nameSize: 13
            onTapped: root.chosen(cell.modelData.source)
        }
    }
}
