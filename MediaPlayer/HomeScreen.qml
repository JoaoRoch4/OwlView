// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The home screen (README §0): over the player when the app opens, and when
// Back leaves the player. For you, Folders (then a folder's files) and
// Playlists in the side rail, a search of all the media at the top. HomeFeed and
// the playlists (C++) say what it lists; it passes the taps on: a medium to
// play, a playlist to play, the storage to browse, and the windows the side
// rail (HomeRail) names: the player, the drawers, the link, the settings.
Rectangle {
    id: root

    required property HomeFeed feed
    required property PlaylistLibrary library
    // "foryou", "folders" or "playlists".
    property string tab: "foryou"
    // The folder open in Folders (one of HomeFeed.folders), while inFolder: a
    // value type can't be null.
    property homeFolder folder
    property bool inFolder: false
    property bool searching: false
    // What the search found (HomeFeed.search), a moment after each change.
    property list<homeItem> results
    readonly property bool landscape: width > height
    // For the rail's badges and its Conversions (Android only).
    property int downloadsActive: 0
    property int conversionsActive: 0
    property bool conversionsAvailable: false
    // Something loaded in the player: the rail's "Now playing".
    property bool canResume: false

    signal mediaChosen(url source)
    signal playlistChosen(int row)
    signal browseStorage()
    // "player", "files", "downloads", "conversions", "link" or "settings".
    signal windowChosen(string key)

    function show(tab: string) {
        root.tab = tab
        root.inFolder = false
        root.closeSearch()
    }

    // Back on the home screen: out of the search, else out of the folder;
    // false when it was in neither.
    function back(): bool {
        if (rail.expanded) {
            rail.expanded = false
            return true
        }
        if (root.searching) {
            root.closeSearch()
            return true
        }
        if (root.inFolder) {
            root.inFolder = false
            return true
        }
        return false
    }

    // Everything at first (the design's), then what the text finds.
    function openSearch() {
        root.results = root.feed.search("")
        root.searching = true
        field.forceActiveFocus()
        Keyboard.show()
    }

    function closeSearch() {
        if (!root.searching)
            return
        root.searching = false
        field.clear()
        Keyboard.hide()
    }

    color: Config.mainColor

    // Hidden: its rows went with the Loader; what Qt and the heap still hold
    // goes back too, as the drawers do.
    onVisibleChanged: {
        if (!visible)
            MemoryCare.release(root.Window.window)
    }

    // Taps stay on the home screen, away from the player under it.
    MouseArea {
        anchors.fill: parent
    }

    Timer {
        id: searchTimer

        interval: 150
        onTriggered: {
            if (root.searching)
                root.results = root.feed.search(field.text)
        }
    }

    // Beside the rail folded; the rail opens over it, not pushing it (the
    // grids would lay out again at every step and lose their scroll).
    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: root.SafeArea.margins.top
        anchors.bottomMargin: root.SafeArea.margins.bottom
        anchors.leftMargin: root.SafeArea.margins.left + rail.railWidth
        anchors.rightMargin: root.SafeArea.margins.right
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            Layout.leftMargin: 16
            Layout.rightMargin: 4
            spacing: 4

            CircleButton {
                visible: root.searching || root.inFolder
                Layout.leftMargin: -12
                source: "icons/arrow-left.svg"
                iconSize: 24
                Accessible.name: qsTr("Back")
                onClicked: root.back()
            }

            SearchBox {
                id: field

                visible: root.searching
                Layout.fillWidth: true
                Layout.rightMargin: 12
                glyph: false
                hint: qsTr("Search all media")
                onTextChanged: searchTimer.restart()
            }

            Label {
                visible: !root.searching
                Layout.fillWidth: true
                text: root.tab === "foryou" ? qsTr("For you")
                    : root.tab === "playlists" ? qsTr("Playlists")
                    : root.inFolder ? root.folder.name : qsTr("Folders")
                color: "white"
                font.pixelSize: 22
                font.weight: Font.Medium
                elide: Text.ElideRight
            }

            CircleButton {
                visible: !root.searching
                source: "icons/search.svg"
                Accessible.name: qsTr("Search")
                onClicked: root.openSearch()
            }
        }

        // Only while shown: hidden, its pictures go (the player needs the
        // memory more).
        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: root.visible
            sourceComponent: root.searching ? searchGrid
                           : root.tab === "foryou" ? forYou
                           : root.tab === "playlists" ? playlistList
                           : root.inFolder ? folderGrid : folderList
        }
    }

    // The content dimmed while the rail is open; a tap folds it.
    Rectangle {
        anchors.fill: parent
        visible: rail.shown > 0
        color: Qt.rgba(0, 0, 0, 0.5 * rail.shown)

        MouseArea {
            anchors.fill: parent
            onClicked: rail.expanded = false
        }
    }

    HomeRail {
        id: rail

        x: root.SafeArea.margins.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        tab: root.tab
        topInset: root.SafeArea.margins.top
        bottomInset: root.SafeArea.margins.bottom
        downloadsActive: root.downloadsActive
        conversionsActive: root.conversionsActive
        conversionsAvailable: root.conversionsAvailable
        canResume: root.canResume
        onChosen: (key) => {
            if (key !== "foryou" && key !== "folders" && key !== "playlists") {
                root.windowChosen(key)
                return
            }
            // The tab on show again: out of its folder (the design's).
            if (key === root.tab)
                root.inFolder = false
            root.tab = key
            root.closeSearch()
        }
    }

    Component {
        id: forYou

        HomeForYou {
            feed: root.feed
            landscape: root.landscape
            onChosen: (source) => root.mediaChosen(source)
            onBrowse: root.browseStorage()
        }
    }

    Component {
        id: folderList

        HomeFolders {
            folders: root.feed.folders
            onOpened: (folder) => {
                root.folder = folder
                root.inFolder = true
            }
            onBrowse: root.browseStorage()
        }
    }

    Component {
        id: folderGrid

        HomeGrid {
            // Read again whenever the feed changes (folders is its list).
            items: root.feed.folders.length >= 0 ? root.feed.folder(root.folder.url) : []
            columns: root.landscape ? 5 : 3
            title: root.folder.summary
            emptyText: qsTr("Nothing matches")
            onChosen: (source) => root.mediaChosen(source)
        }
    }

    Component {
        id: searchGrid

        HomeGrid {
            items: root.results
            columns: root.landscape ? 5 : 2
            title: root.results.length === 1 ? qsTr("1 result")
                                             : qsTr("%1 results").arg(root.results.length)
            emptyText: qsTr("Nothing matches")
            onChosen: (source) => root.mediaChosen(source)
        }
    }

    Component {
        id: playlistList

        HomePlaylists {
            library: root.library
            feed: root.feed
            onChosen: (row) => root.playlistChosen(row)
        }
    }
}
