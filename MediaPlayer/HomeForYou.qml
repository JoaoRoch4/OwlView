// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The home screen's For you (README §0), from HomeFeed: Continue watching and
// Recently added as rows, Recommended as a grid (2 across, 4 in landscape),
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
                onChosen: (source) => root.chosen(source)
            }

            HomeRow {
                width: parent.width
                title: qsTr("Recently added")
                items: root.feed.recentlyAdded
                tileWidth: root.landscape ? 180 : 150
                onChosen: (source) => root.chosen(source)
            }

            Column {
                x: 16
                width: parent.width - 32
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
}
