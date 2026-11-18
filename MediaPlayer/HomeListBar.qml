// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import MediaControls
import io.qt.filenameprovider

// A home screen list's top line (the user's request, 2026-10-25: the
// drawers' tile size and sort at the top of For you and Folders): its title
// on the left, then the order (HomeSortMenu) and the tile size (a tap the
// next one, a hold the three: HomeViewMenu), on HomeFeed's, kept.
RowLayout {
    id: root

    required property HomeFeed feed
    property string title
    // Off where only the order applies.
    property bool viewButton: true

    spacing: 0

    SectionLabel {
        Layout.fillWidth: true
        text: root.title
        elide: Text.ElideRight
    }

    HeaderButton {
        id: sortButton

        source: ControlImages.iconSource("Sort_Icon")
        Accessible.name: qsTr("Sort")
        onClicked: sortMenu.popup(sortButton, 0, sortButton.height)

        HomeSortMenu {
            id: sortMenu

            feed: root.feed
        }
    }

    // The "i": the masonry's titles over its pictures (HomeFeed.names), lit
    // while on; only where the tiles have none of their own.
    HeaderButton {
        objectName: "namesButton"
        visible: root.viewButton && (root.feed.view === TileLayout.Masonry
                                     || root.feed.view === TileLayout.Single)
        source: ControlImages.iconSource("Info_Icon")
        active: root.feed.names
        Accessible.name: root.feed.names ? qsTr("Hide the titles") : qsTr("Show the titles")
        onClicked: root.feed.names = !root.feed.names
    }

    HeaderButton {
        id: viewButton

        visible: root.viewButton
        source: viewMenu.iconFor(root.feed.view)
        Accessible.name: qsTr("View")
        onClicked: root.feed.nextView()
        onPressAndHold: {
            Haptics.longPress()
            viewMenu.popup(viewButton, 0, viewButton.height)
        }

        HomeViewMenu {
            id: viewMenu

            feed: root.feed
        }
    }
}
