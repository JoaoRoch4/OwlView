// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import MediaControls
import Config
import io.qt.filenameprovider

// The home screen's side rail (the user's request, 2026-10-24, in place of
// the bottom bar): every window as a big icon, the tab on show white in a
// pill, the others grey. Pulled sideways, or by ☰, it widens over the content
// and names them; a pull back, a tap on the scrim or a choice folds it again.
// The tabs (For you, Folders, Playlists) change the home screen; the others
// open the search, the player, a drawer, the link dialog or the settings
// (chosen). Where a list of files shows (listTools), the drawers' sort and
// view buttons too, on HomeFeed's order and view (2026-10-25, the user's
// request), and "Add this folder" in an open folder.
Rectangle {
    id: root

    required property HomeFeed feed
    property string tab
    // A folder's files, the folders or the search on show: sort and view.
    property bool listTools: false
    // A folder open: it can go to the playlist whole.
    property bool inFolder: false
    property int downloadsActive: 0
    property int conversionsActive: 0
    property bool conversionsAvailable: false
    // Something loaded in the player to go back to.
    property bool canResume: false
    property real topInset: 0
    property real bottomInset: 0
    property bool expanded: false

    // Half the first size (the user's request, 2026-10-25).
    readonly property int railWidth: 36
    readonly property int openWidth: 124
    // 0 folded, 1 open; follows the finger while pulled.
    property real dragOpen: 0
    property bool dragging: false
    readonly property real openness: dragging ? dragOpen : expanded ? 1 : 0
    property real shown: openness

    signal chosen(string key)

    function choose(key: string) {
        root.expanded = false
        root.chosen(key)
    }

    Behavior on shown {
        enabled: !root.dragging

        NumberAnimation {
            duration: 220
            easing.type: Easing.OutCubic
        }
    }

    width: railWidth + (openWidth - railWidth) * shown
    color: "#1b1b1b"
    clip: true

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Qt.rgba(1, 1, 1, 0.08)
    }

    // A pull sideways opens or folds it, at the finger's speed (EdgeDrag's
    // rules: past a third of the way, or a flick).
    DragHandler {
        property real from: 0
        property real velocity: 0

        target: null
        yAxis.enabled: false

        onActiveChanged: {
            if (active) {
                from = root.shown
                root.dragOpen = from
                root.dragging = true
                return
            }
            const open = velocity > 600 || (velocity > -600 && root.dragOpen > 0.35)
            root.dragging = false
            root.expanded = open
        }
        onActiveTranslationChanged: {
            if (!active)
                return
            velocity = centroid.velocity.x
            root.dragOpen = Math.max(0, Math.min(1, from + activeTranslation.x
                                                       / (root.openWidth - root.railWidth)))
        }
    }

    Flickable {
        anchors.fill: parent
        anchors.topMargin: root.topInset
        anchors.bottomMargin: root.bottomInset
        contentHeight: column.height
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: column

            width: parent.width
            topPadding: 8
            bottomPadding: 8

            RailItem {
                label: root.expanded ? qsTr("Hide the names") : qsTr("Show the names")
                glyph: ControlImages.iconSource("Menu_Icon")
                showLabel: false
                onClicked: root.expanded = !root.expanded
            }

            RailItem {
                key: "foryou"
                label: qsTr("For you")
                glyph: Qt.resolvedUrl("icons/house.svg")
            }

            RailItem {
                key: "folders"
                label: qsTr("Folders")
                glyph: Qt.resolvedUrl("icons/folder_closed.svg")
            }

            RailItem {
                key: "playlists"
                label: qsTr("Playlists")
                glyph: ControlImages.iconSource("Playlist_Icon")
            }

            RailItem {
                key: "search"
                label: qsTr("Search")
                glyph: Qt.resolvedUrl("icons/search.svg")
            }

            // The drawers' header buttons, for the list on show.
            Rectangle {
                visible: root.listTools
                x: 8
                width: parent.width - 16
                height: 1
                color: Qt.rgba(1, 1, 1, 0.08)
            }

            // The order (HomeFeed.sortBy, kept for the next run), as the file
            // browser's menu.
            RailItem {
                id: sortItem

                visible: root.listTools
                label: qsTr("Sort")
                glyph: ControlImages.iconSource("Sort_Icon")
                onClicked: sortMenu.popup(sortItem, sortItem.width, 0)

                SmoothMenu {
                    id: sortMenu

                    MenuItem {
                        text: qsTr("Name, A to Z")
                        checkable: true
                        checked: root.feed.sortKey === HomeFeed.ByName && root.feed.ascending
                        onTriggered: root.feed.sortBy(HomeFeed.ByName, true)
                    }
                    MenuItem {
                        text: qsTr("Name, Z to A")
                        checkable: true
                        checked: root.feed.sortKey === HomeFeed.ByName && !root.feed.ascending
                        onTriggered: root.feed.sortBy(HomeFeed.ByName, false)
                    }
                    MenuItem {
                        text: qsTr("Newest first")
                        checkable: true
                        checked: root.feed.sortKey === HomeFeed.ByDate && !root.feed.ascending
                        onTriggered: root.feed.sortBy(HomeFeed.ByDate, false)
                    }
                    MenuItem {
                        text: qsTr("Oldest first")
                        checkable: true
                        checked: root.feed.sortKey === HomeFeed.ByDate && root.feed.ascending
                        onTriggered: root.feed.sortBy(HomeFeed.ByDate, true)
                    }
                    MenuItem {
                        text: qsTr("Largest first")
                        checkable: true
                        checked: root.feed.sortKey === HomeFeed.BySize && !root.feed.ascending
                        onTriggered: root.feed.sortBy(HomeFeed.BySize, false)
                    }
                    MenuItem {
                        text: qsTr("Smallest first")
                        checkable: true
                        checked: root.feed.sortKey === HomeFeed.BySize && root.feed.ascending
                        onTriggered: root.feed.sortBy(HomeFeed.BySize, true)
                    }
                    MenuItem {
                        text: qsTr("Type, A to Z")
                        checkable: true
                        checked: root.feed.sortKey === HomeFeed.ByType && root.feed.ascending
                        onTriggered: root.feed.sortBy(HomeFeed.ByType, true)
                    }
                    MenuItem {
                        text: qsTr("Type, Z to A")
                        checkable: true
                        checked: root.feed.sortKey === HomeFeed.ByType && !root.feed.ascending
                        onTriggered: root.feed.sortBy(HomeFeed.ByType, false)
                    }
                    // A random order, new at each tap.
                    MenuItem {
                        text: qsTr("Scramble")
                        checkable: true
                        checked: root.feed.sortKey === HomeFeed.Scrambled
                        onTriggered: root.feed.sortBy(HomeFeed.Scrambled, true)
                    }
                }
            }

            // Masonry, Double row, List, as the drawers' view button: a tap
            // the next one, a hold the three.
            RailItem {
                id: viewItem

                visible: root.listTools
                label: qsTr("View")
                glyph: root.viewIcon(root.feed.view)
                onClicked: root.feed.nextView()
                onPressAndHold: {
                    Haptics.longPress()
                    viewMenu.popup(viewItem, viewItem.width, 0)
                }

                SmoothMenu {
                    id: viewMenu

                    MenuItem {
                        text: qsTr("Masonry")
                        icon.source: root.viewIcon(TileLayout.Masonry)
                        checkable: true
                        checked: root.feed.view === TileLayout.Masonry
                        onTriggered: root.feed.view = TileLayout.Masonry
                    }
                    MenuItem {
                        text: qsTr("Double row")
                        icon.source: root.viewIcon(TileLayout.Double)
                        checkable: true
                        checked: root.feed.view === TileLayout.Double
                        onTriggered: root.feed.view = TileLayout.Double
                    }
                    MenuItem {
                        text: qsTr("List")
                        icon.source: root.viewIcon(TileLayout.List)
                        checkable: true
                        checked: root.feed.view === TileLayout.List
                        onTriggered: root.feed.view = TileLayout.List
                    }
                }
            }

            // The folder open, to the playlist on show (as the browser's +).
            RailItem {
                visible: root.inFolder
                key: "addfolder"
                label: qsTr("Add this folder")
                glyph: ControlImages.iconSource("Add_folder")
            }

            Rectangle {
                x: 8
                width: parent.width - 16
                height: 1
                color: Qt.rgba(1, 1, 1, 0.08)
            }

            RailItem {
                visible: root.canResume
                key: "player"
                label: qsTr("Now playing")
                glyph: ControlImages.plainIconSource("Play_Icon")
            }

            // The playlist drawer, over the home screen.
            RailItem {
                key: "playlist"
                label: qsTr("Playlist")
                glyph: Qt.resolvedUrl("icons/list.svg")
            }

            RailItem {
                key: "files"
                label: qsTr("Files")
                glyph: Qt.resolvedUrl("icons/folder_open.svg")
            }

            RailItem {
                key: "downloads"
                label: qsTr("Downloads")
                glyph: Qt.resolvedUrl("icons/download.svg")
                count: root.downloadsActive
            }

            RailItem {
                visible: root.conversionsAvailable
                key: "conversions"
                label: qsTr("Conversions")
                glyph: Qt.resolvedUrl("icons/shrink.svg")
                count: root.conversionsActive
            }

            RailItem {
                key: "link"
                label: qsTr("Open link")
                glyph: Qt.resolvedUrl("icons/link.svg")
            }

            RailItem {
                key: "settings"
                label: qsTr("Settings")
                glyph: Qt.resolvedUrl("icons/settings.svg")
            }
        }
    }

    // ViewButton's icons, for the view on show.
    function viewIcon(mode: int): url {
        return Qt.resolvedUrl(mode === TileLayout.Double ? "icons/grid-2x2.svg"
                            : mode === TileLayout.List ? "icons/list.svg"
                                                       : "icons/square.svg")
    }

    // A 40 dp line: the icon (20 dp) centered in the folded rail, in a pill
    // that stretches as the rail opens; the name fades in beside it.
    component RailItem: AbstractButton {
        id: item

        property string key
        property string label
        property url glyph
        property int count: 0
        property bool showLabel: true
        readonly property bool selected: key !== "" && key === root.tab
        readonly property color tint: selected ? "white" : Config.secondaryTextColor

        width: parent ? parent.width : 0
        height: 40
        Accessible.name: label
        onClicked: {
            if (item.key !== "")
                root.choose(item.key)
        }

        background: Rectangle {
            x: 2
            y: 4
            width: Math.max(32, item.width - 4)
            height: 32
            radius: 16
            color: item.down ? Qt.rgba(1, 1, 1, 0.12)
                 : item.selected ? Config.activeColor : "transparent"
        }

        contentItem: Item {
            Icon {
                id: mark

                x: 18 - width / 2 - item.leftPadding
                anchors.verticalCenter: parent.verticalCenter
                size: 20
                source: item.glyph
                tint: item.tint
            }

            // The number waiting or under way, while any are.
            Rectangle {
                visible: item.count > 0
                x: mark.x + mark.width - 6
                y: mark.y - 5
                width: Math.max(12, countText.implicitWidth + 6)
                height: 12
                radius: 6
                color: Config.highlightColor

                Label {
                    id: countText

                    anchors.centerIn: parent
                    text: String(item.count)
                    color: Config.mainColor
                    font.pixelSize: 8
                    font.bold: true
                }
            }

            Label {
                visible: item.showLabel && root.shown > 0
                opacity: root.shown
                x: 38 - item.leftPadding
                width: root.openWidth - 42
                anchors.verticalCenter: parent.verticalCenter
                text: item.label
                color: item.selected ? "white" : "#d0d0d0"
                font.pixelSize: 13
                font.weight: Font.Medium
                elide: Text.ElideRight
            }
        }
    }
}
