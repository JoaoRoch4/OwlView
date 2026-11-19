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
// Three places (the user's request, 2026-11-19): hidden (0 dp), folded (the
// icons) and open (the names). RailSwipe, over the whole home screen, pulls
// it a step left or right with the finger; hideAfter ms without a finger on
// the home screen hide it whole, and the home screen showing again brings it
// back folded.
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
    // Out of the screen whole: the content takes its width.
    property bool hidden: false
    // A finger on the home screen (RailSwipe): the rail stays meanwhile.
    property bool touching: false
    // The idle time before it hides (the user's choice, 2026-11-19).
    property int hideAfter: 300

    // Half the first size (the user's request, 2026-10-25).
    readonly property int railWidth: 36
    readonly property int openWidth: 124
    // The width the content beside it keeps: the settled one, so the grids
    // lay out once a change, not at every step of the animation.
    readonly property real restWidth: hidden ? 0 : railWidth
    // -1 hidden, 0 folded, 1 open; follows the finger while pulled.
    property real dragOpen: 0
    property bool dragging: false
    // Where the pull began.
    property real pullFrom: 0
    readonly property real openness: dragging ? dragOpen : hidden ? -1 : expanded ? 1 : 0
    property real shown: openness

    signal chosen(string key)

    function choose(key: string) {
        root.expanded = false
        root.chosen(key)
    }

    // The width at a place between -1 and 1, and back.
    function widthAt(level: real): real {
        return level < 0 ? root.railWidth * (1 + level)
                         : root.railWidth + (root.openWidth - root.railWidth) * level
    }

    function levelAt(w: real): real {
        return w < root.railWidth ? w / root.railWidth - 1
                                  : (w - root.railWidth) / (root.openWidth - root.railWidth)
    }

    function beginPull(): void {
        root.pullFrom = root.shown
        root.dragOpen = root.shown
        root.dragging = true
    }

    // dx: the finger's way from where the pull began, in px.
    function pull(dx: real): void {
        const w = root.widthAt(root.pullFrom) + dx
        root.dragOpen = root.levelAt(Math.max(0, Math.min(root.openWidth, w)))
    }

    // A step on past 0.35 of it, as EdgeDrag; a flick (px/s) one step its way.
    function endPull(velocity: real): void {
        const at = root.dragOpen
        let level = 0
        if (velocity > 600)
            level = Math.min(1, Math.floor(at) + 1)
        else if (velocity < -600)
            level = Math.max(-1, Math.ceil(at) - 1)
        else if (at > root.pullFrom)
            level = Math.min(1, Math.floor(at + 0.65))
        else
            level = Math.max(-1, Math.ceil(at - 0.65))
        root.hidden = level === -1
        root.expanded = level === 1
        root.dragging = false
        root.rest()
    }

    // Folded, and the idle time from the start.
    function wake(): void {
        root.hidden = false
        root.expanded = false
        root.rest()
    }

    function canRest(): bool {
        return root.visible && !root.hidden && !root.touching && !root.dragging
                && !sortMenu.opened && !viewMenu.opened
    }

    function rest(): void {
        if (root.canRest())
            idle.restart()
        else
            idle.stop()
    }

    onTouchingChanged: root.rest()
    onExpandedChanged: root.rest()
    onVisibleChanged: {
        if (root.visible)
            root.wake()
        else
            idle.stop()
    }
    Component.onCompleted: root.rest()

    Timer {
        id: idle

        interval: root.hideAfter
        onTriggered: {
            if (!root.canRest())
                return
            root.expanded = false
            root.hidden = true
        }
    }

    Behavior on shown {
        enabled: !root.dragging

        NumberAnimation {
            duration: 220
            easing.type: Easing.OutCubic
        }
    }

    width: widthAt(shown)
    color: "#1b1b1b"
    clip: true

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Qt.rgba(1, 1, 1, 0.08)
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
                objectName: "railSort"
                onClicked: sortMenu.popup(sortItem, sortItem.width, 0)

                HomeSortMenu {
                    id: sortMenu

                    objectName: "railSortMenu"
                    feed: root.feed
                    onClosed: root.rest()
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

                HomeViewMenu {
                    id: viewMenu

                    feed: root.feed
                    onClosed: root.rest()
                }
            }

            // The "i": the masonry's titles (HomeFeed.names), as the lists'
            // top bars; For you's Recommended has it here alone.
            RailItem {
                objectName: "railNames"
                visible: root.listTools && (root.feed.view === TileLayout.Masonry
                                            || root.feed.view === TileLayout.Single)
                lit: root.feed.names
                label: root.feed.names ? qsTr("Hide the titles") : qsTr("Show the titles")
                glyph: ControlImages.iconSource("Info_Icon")
                onClicked: root.feed.names = !root.feed.names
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
                            : mode === TileLayout.Single ? "icons/square.svg"
                                                         : "icons/masonry.svg")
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
        // A switch's item while it is on, lit as the tab on show.
        property bool lit: false
        readonly property bool selected: lit || (key !== "" && key === root.tab)
        readonly property color tint: selected ? "white" : Config.secondaryTextColor

        objectName: item.key !== "" ? "rail_" + item.key : ""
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
                opacity: Math.max(0, root.shown)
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
