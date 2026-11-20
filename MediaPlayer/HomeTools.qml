// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import MediaControls
import io.qt.filenameprovider

// The list on show's options, in the home screen's top line (the user's
// request, 2026-11-19, design B: they were the side rail's middle and the
// lists' top lines). The order (HomeSortMenu), the view (a tap the next
// one, a hold the four: HomeViewMenu), the masonry's titles (the "i") and,
// in an open folder, "Add this folder"; each only where it applies, on
// HomeFeed's, kept.
RowLayout {
    id: root

    required property HomeFeed feed
    // A folder's files, the folders, For you or the search on show.
    property bool listTools: false
    // A folder open: it can go to the playlist whole.
    property bool inFolder: false
    // A menu of these open: the top line and the rail stay meanwhile.
    readonly property bool menuOpen: sortMenu.opened || viewMenu.opened

    signal addFolder()

    spacing: 0

    CircleButton {
        id: sortButton

        objectName: "sortButton"
        visible: root.listTools
        source: ControlImages.iconSource("Sort_Icon")
        Accessible.name: qsTr("Sort")
        onClicked: sortMenu.popup(sortButton, 0, sortButton.height)

        HomeSortMenu {
            id: sortMenu

            objectName: "sortMenu"
            feed: root.feed
        }
    }

    CircleButton {
        id: viewButton

        objectName: "viewButton"
        visible: root.listTools
        source: viewMenu.iconFor(root.feed.view)
        Accessible.name: qsTr("View")
        onClicked: root.feed.nextView()
        onPressAndHold: {
            Haptics.longPress()
            viewMenu.popup(viewButton, 0, viewButton.height)
        }

        HomeViewMenu {
            id: viewMenu

            objectName: "viewMenu"
            feed: root.feed
        }
    }

    // The "i": the masonry's titles over its pictures (HomeFeed.names), lit
    // while on; only where the tiles have none of their own.
    CircleButton {
        objectName: "namesButton"
        visible: root.listTools && (root.feed.view === TileLayout.Masonry
                                    || root.feed.view === TileLayout.Single)
        source: ControlImages.iconSource("Info_Icon")
        active: root.feed.names
        Accessible.name: root.feed.names ? qsTr("Hide the titles") : qsTr("Show the titles")
        onClicked: root.feed.names = !root.feed.names
    }

    // The folder open, to the playlist on show (as the browser's +).
    CircleButton {
        objectName: "addFolderButton"
        visible: root.inFolder
        source: ControlImages.iconSource("Add_folder")
        Accessible.name: qsTr("Add this folder")
        onClicked: root.addFolder()
    }
}
