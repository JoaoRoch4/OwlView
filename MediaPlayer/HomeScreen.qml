// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The home screen (README §0): over the player when the app opens, and when
// Back leaves the player. For you, Folders (then a folder's files) and
// Playlists at the bottom, a search of all the media at the top. HomeFeed and
// the playlists (C++) say what it lists; it passes the taps on: a medium to
// play, a playlist to play, the storage to browse.
Rectangle {
    id: root

    required property HomeFeed feed
    required property PlaylistLibrary library
    // "foryou", "folders" or "playlists".
    property string tab: "foryou"
    // The folder open in Folders (one of HomeFeed.folders), or null.
    property var folder: null
    property bool searching: false
    // What the search found (HomeFeed.search), a moment after each change.
    property var results: []
    readonly property bool landscape: width > height

    signal mediaChosen(url source)
    signal playlistChosen(int row)
    signal browseStorage()

    function show(tab: string) {
        root.tab = tab
        root.folder = null
        root.closeSearch()
    }

    // Back on the home screen: out of the search, else out of the folder;
    // false when it was in neither.
    function back(): bool {
        if (root.searching) {
            root.closeSearch()
            return true
        }
        if (root.folder !== null) {
            root.folder = null
            return true
        }
        return false
    }

    // Everything at first (the design's), then what the text finds.
    function openSearch() {
        root.results = root.feed.search("")
        root.searching = true
        field.forceActiveFocus()
        Qt.inputMethod.show() // qmllint disable missing-property
    }

    function closeSearch() {
        if (!root.searching)
            return
        root.searching = false
        field.clear()
        Qt.inputMethod.hide() // qmllint disable missing-property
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

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: root.SafeArea.margins.top
        anchors.leftMargin: root.SafeArea.margins.left
        anchors.rightMargin: root.SafeArea.margins.right
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            Layout.leftMargin: 16
            Layout.rightMargin: 4
            spacing: 4

            CircleButton {
                visible: root.searching || root.folder !== null
                Layout.leftMargin: -12
                source: "icons/arrow-left.svg"
                iconSize: 24
                Accessible.name: qsTr("Back")
                onClicked: root.back()
            }

            SearchField {
                id: field

                visible: root.searching
                Layout.fillWidth: true
                Layout.rightMargin: 12
                glyph: false
                placeholderText: qsTr("Search all media")
                onTextChanged: searchTimer.restart()
            }

            Label {
                visible: !root.searching
                Layout.fillWidth: true
                text: root.tab === "foryou" ? qsTr("For you")
                    : root.tab === "playlists" ? qsTr("Playlists")
                    : root.folder !== null ? root.folder.name : qsTr("Folders")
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
                           : root.folder !== null ? folderGrid : folderList
        }

        HomeNavBar {
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            tab: root.tab
            bottomInset: root.SafeArea.margins.bottom
            // The tab on show again: out of its folder (the design's).
            onChosen: (tab) => {
                if (tab === root.tab)
                    root.folder = null
                root.tab = tab
                root.closeSearch()
            }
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
            onOpened: (folder) => root.folder = folder
            onBrowse: root.browseStorage()
        }
    }

    Component {
        id: folderGrid

        HomeGrid {
            // Read again whenever the feed changes (folders is its list).
            items: root.feed.folders.length >= 0 && root.folder !== null
                   ? root.feed.folder(root.folder.url) : []
            columns: root.landscape ? 5 : 3
            title: root.folder !== null ? root.folder.summary : ""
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
