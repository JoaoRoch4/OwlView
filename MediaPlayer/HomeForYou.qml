// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The home screen's For you (README §0), from HomeFeed: Continue watching and
// Recently added as rows, Recommended as a grid (2 across, 4 in landscape).
// With none of them yet, a spinner while the folders are walked, then
// "Browse storage" (no "All files access", or no media).
Flickable {
    id: root

    required property HomeFeed feed
    property bool landscape: false
    readonly property bool empty: feed.continueWatching.length === 0
                                  && feed.recentlyAdded.length === 0
                                  && feed.recommended.length === 0

    signal chosen(url source)
    signal browse()

    contentHeight: column.height
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity

    Column {
        id: column

        width: root.width
        topPadding: 8
        bottomPadding: 24
        spacing: 24

        HomeRow {
            width: column.width
            title: qsTr("Continue watching")
            items: root.feed.continueWatching
            tileWidth: root.landscape ? 220 : 200
            onChosen: (source) => root.chosen(source)
        }

        HomeRow {
            width: column.width
            title: qsTr("Recently added")
            items: root.feed.recentlyAdded
            tileWidth: root.landscape ? 180 : 150
            onChosen: (source) => root.chosen(source)
        }

        Column {
            x: 16
            width: column.width - 32
            spacing: 12
            visible: root.feed.recommended.length > 0

            SectionLabel {
                text: qsTr("Recommended")
            }

            Grid {
                id: grid

                width: parent.width
                columns: root.landscape ? 4 : 2
                columnSpacing: 12
                rowSpacing: 16

                Repeater {
                    model: root.feed.recommended

                    delegate: HomeTile {
                        required property homeItem modelData

                        width: (grid.width - grid.columnSpacing * (grid.columns - 1)) / grid.columns
                        item: modelData
                        onTapped: root.chosen(modelData.source)
                    }
                }
            }
        }

        BusyIndicator {
            x: (column.width - width) / 2
            visible: root.empty && root.feed.scanning
            running: visible
        }

        HomeBrowseRow {
            width: column.width
            visible: root.empty && !root.feed.scanning
            onClicked: root.browse()
        }
    }
}
