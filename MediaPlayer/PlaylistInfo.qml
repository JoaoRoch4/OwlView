// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import QtQuick.Layouts
import MediaControls
import Config
import io.qt.filenameprovider

// The playlist drawer (the Claude Design handoff's 2a and 4a): from the right
// edge in portrait, the whole screen in landscape. One header line (back, the
// title, loop, search, sort, view, clear, add), the search under it when
// open, and the entries as frames at their pictures' shape (TileLayout) in
// the view picked: Masonry (a feed in portrait, rows of two at most in
// landscape), Double row (two side by side) or List; only List has the ≡
// handles that reorder. It shows the C++
// playlist (PlaylistModel, filtered by PlaylistSearch) and passes the user's
// taps on.
SlidingPanel {
    id: root

    // The playlist on show (the library's), and the library for the tabs.
    required property PlaylistModel playlist
    required property PlaylistLibrary library
    // The entry playing is marked only in the playlist that plays.
    readonly property bool playingHere: root.library.playing === root.playlist
    required property ScenePreview preview
    // What a held entry offers (the item menu).
    required property FileActions fileActions
    // PlayerSession.LoopMode; a tap on its button asks for the next one.
    property int loopMode: PlayerSession.LoopOff
    readonly property bool landscape: parent ? parent.width > parent.height : false
    // Room the header leaves on the right for the player's top corner
    // buttons (Main.qml), 136 dp where they show over the drawer.
    property real cornerRoom: 0
    property bool searchOpen: false

    signal itemTapped(int index)
    // The "add" button: the file browser opens.
    signal addTapped()
    // "Add folder": the file browser on Movies, to tap + on a folder.
    signal addFolderTapped()
    signal loopTapped()

    // Two digits at least: 7 -> "07".
    function pad(n: int): string {
        return (n < 10 ? "0" : "") + n
    }

    function clock(ms: real): string {
        const seconds = Math.floor(ms / 1000)
        const hours = Math.floor(seconds / 3600)
        const rest = root.pad(Math.floor(seconds / 60) % 60) + ":" + root.pad(seconds % 60)
        return hours > 0 ? hours + ":" + rest : rest
    }

    // The entry playing, in the middle of the list.
    function showCurrent(): void {
        const row = layout.rowOf(searchField.text === "" ? root.playlist.currentIndex : -1)
        if (row >= 0)
            list.positionViewAtIndex(row, ListView.Center)
    }

    // A drawer from the right edge, as the file browser is from the left;
    // the whole screen in landscape.
    width: !parent ? 0 : landscape ? parent.width : Math.round(parent.width * 0.9)
    height: parent ? parent.height : 0
    x: !parent ? 0 : parent.width - width * (1 - slideOut)
    visible: slideOut < 1
    radius: landscape ? 0 : 16
    topRightRadius: 0
    bottomRightRadius: 0
    color: landscape ? Config.landscapeDrawerColor : Config.drawerColor

    // Once the list is laid out again (it empties while the drawer is
    // closed, or shows another playlist), placed by place().
    property bool placePending: false
    // The entry current when the drawer last placed its list or closed; -2
    // while unknown (a new run, another playlist): then the kept top wins.
    property int seenCurrent: -2

    // Where the list opens: the entry playing in the middle when another one
    // started since the drawer closed; else where the user left it
    // (PlaylistModel.viewTop, saved with the playlist); else the entry
    // playing.
    function place(): void {
        const searching = searchField.text !== ""
        const current = root.playlist.currentIndex
        const moved = current >= 0 && root.seenCurrent !== -2 && current !== root.seenCurrent
        root.seenCurrent = current
        if (!moved && !searching && list.showSourceRow(root.playlist.viewTop))
            return
        root.showCurrent()
    }

    // Closed: its pictures went with its rows (TileLayout.active); what Qt
    // and the heap still hold goes back too (the user's request).
    onVisibleChanged: {
        if (visible) {
            root.placePending = true
        } else {
            root.seenCurrent = root.playlist ? root.playlist.currentIndex : -2
            MemoryCare.release(root.Window.window)
        }
    }

    // Another tab: its own place.
    onPlaylistChanged: {
        root.seenCurrent = -2
        root.placePending = root.visible
    }

    Connections {
        target: layout

        function onLaidOut() {
            if (!root.placePending || !root.playlist)
                return
            root.placePending = false
            root.place()
        }
    }

    // Not while a finger moves it: then it follows the finger.
    Behavior on slideOut {
        enabled: !root.dragging

        NumberAnimation {
            duration: 250
            easing.type: Easing.OutCubic
        }
    }

    // README §8: a shadow toward the player in portrait (none full screen).
    RectangularShadow {
        anchors.fill: root
        z: -1
        visible: !root.landscape
        offset.x: -10
        blur: 32
        radius: root.radius
        color: Qt.rgba(0, 0, 0, 0.6)
    }

    // Taps on the panel stay on it, away from the video below.
    MouseArea {
        anchors.fill: root
        preventStealing: true
    }

    // The menu a held entry opens.
    ItemActions {
        id: itemActions

        fileActions: root.fileActions
        playlist: root.playlist
    }

    // README §17: grey, not red (the files stay where they are).
    ConfirmDialog {
        id: clearPopup

        question: qsTr("Clear the playlist?")
        confirmText: qsTr("Clear")
        danger: false
        onConfirmed: root.playlist.clear()
    }

    ColumnLayout {
        anchors.fill: root
        anchors.topMargin: 6
        anchors.leftMargin: root.landscape ? 20 : 12
        anchors.rightMargin: root.landscape ? 20 : 12
        anchors.bottomMargin: root.landscape ? 0 : 12
        spacing: 6

        // One line, centered; its buttons narrow when the drawer is. Clear
        // of the player's top corner buttons when they are over it.
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            Layout.rightMargin: root.cornerRoom

            RowLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width + 8, implicitWidth)
                height: parent.height
                spacing: 0

                HeaderButton {
                    source: "icons/arrow-left.svg"
                    onClicked: root.open = false
                }

                Label {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 40
                    Layout.preferredWidth: implicitWidth
                    leftPadding: 6
                    rightPadding: 6
                    text: qsTr("Playlist (%1)").arg(root.playlist.count)
                    color: "white"
                    font.pixelSize: 16
                    font.bold: true
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                }

                // Off, one, all: the playback bar's loop button, mirrored.
                HeaderButton {
                    source: root.loopMode === PlayerSession.LoopOne
                            ? ControlImages.plainIconSource("Single_Loop")
                            : root.loopMode === PlayerSession.LoopAll
                              ? ControlImages.plainIconSource("Loop_Playlist")
                              : ControlImages.iconSource("Loop_Icon")
                    onClicked: root.loopTapped()
                }

                // Closing the search drops its filter.
                HeaderButton {
                    source: "icons/search.svg"
                    active: root.searchOpen
                    onClicked: {
                        root.searchOpen = !root.searchOpen
                        if (root.searchOpen) {
                            searchField.forceActiveFocus()
                        } else {
                            searchField.text = ""
                        }
                    }
                }

                // Puts the list in order (PlaylistModel::sort).
                HeaderButton {
                    source: ControlImages.iconSource("Sort_Icon")
                    enabled: root.playlist.count > 1
                    onClicked: sortMenu.popup()

                    SmoothMenu {
                        id: sortMenu

                        MenuItem {
                            text: qsTr("Name, A to Z")
                            onTriggered: root.playlist.sort(PlaylistModel.ByName, true)
                        }
                        MenuItem {
                            text: qsTr("Name, Z to A")
                            onTriggered: root.playlist.sort(PlaylistModel.ByName, false)
                        }
                        MenuItem {
                            text: qsTr("Shortest first")
                            onTriggered: root.playlist.sort(PlaylistModel.ByDuration, true)
                        }
                        MenuItem {
                            text: qsTr("Longest first")
                            onTriggered: root.playlist.sort(PlaylistModel.ByDuration, false)
                        }
                        MenuItem {
                            text: qsTr("Newest first")
                            onTriggered: root.playlist.sort(PlaylistModel.ByDate, false)
                        }
                        MenuItem {
                            text: qsTr("Oldest first")
                            onTriggered: root.playlist.sort(PlaylistModel.ByDate, true)
                        }
                        MenuItem {
                            text: qsTr("Largest first")
                            onTriggered: root.playlist.sort(PlaylistModel.BySize, false)
                        }
                        MenuItem {
                            text: qsTr("Smallest first")
                            onTriggered: root.playlist.sort(PlaylistModel.BySize, true)
                        }
                        MenuItem {
                            text: qsTr("By type (videos, audio, pictures, links)")
                            onTriggered: root.playlist.sort(PlaylistModel.ByType, true)
                        }
                        MenuItem {
                            text: qsTr("By folder")
                            onTriggered: root.playlist.sort(PlaylistModel.ByFolder, true)
                        }
                        MenuSeparator {}
                        // A random order, once (shuffle picks what plays next).
                        MenuItem {
                            text: qsTr("Scramble")
                            onTriggered: root.playlist.shuffleOrder()
                        }
                        MenuItem {
                            text: qsTr("Reverse the order")
                            onTriggered: root.playlist.reverse()
                        }
                    }
                }

                // Masonry, Double row, List (a hold offers the three).
                ViewButton {
                    layout: layout
                }

                // Empties the list, once confirmed.
                HeaderButton {
                    source: ControlImages.iconSource("Trash_Icon")
                    enabled: root.playlist.count > 0
                    onClicked: clearPopup.open()
                }

                HeaderButton {
                    source: ControlImages.iconSource("Add_folder")
                    onClicked: root.addFolderTapped()
                }

                HeaderButton {
                    source: ControlImages.iconSource("Add_file")
                    onClicked: root.addTapped()
                }
            }
        }

        PlaylistTabs {
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            library: root.library
        }

        SearchBox {
            id: searchField

            Layout.fillWidth: true
            visible: root.searchOpen
            hint: qsTr("Search the playlist")
        }

        TileView {
            id: list

            Layout.fillWidth: true
            Layout.fillHeight: true
            // A line dragged by its handle keeps the list still.
            interactive: raisedSourceRow < 0
            restoresScroll: false
            // Kept with the playlist (saved), unless the list is a search's.
            onTopScrolled: sourceRow => {
                if (searchField.text === "" && root.playlist)
                    root.playlist.viewTop = sourceRow
            }
            layout: TileLayout {
                id: layout

                // The entries that match the search (C++), each with its place
                // in the playlist (playlistRow), which is what the taps pass on.
                model: PlaylistSearch {
                    id: search

                    playlist: root.playlist
                    text: searchField.text
                }
                // Nothing laid out while the drawer is closed.
                active: root.visible
                width: list.width
                rowHeight: root.landscape ? 146 : 200
                gap: 4
                feed: !root.landscape
                feedMaxHeight: 375
                settingsKey: "playlist"
            }

            tileDelegate: MediaTile {
                id: tile

                required property int tileWidth
                required property int tileHeight
                required property bool showDuration
                required property int playlistRow
                required property url source
                required property string name
                required property string kind
                required property url thumbnail
                required property real duration
                required property real aspect
                required property string ext

                width: tileWidth
                height: tileHeight
                feed: layout.feed && layout.mode === TileLayout.Masonry
                mediaSource: source
                thumbnailUrl: thumbnail
                shape: aspect
                preview: root.preview
                previewable: kind === "video"
                icon: Images.iconSource(kind === "audio" ? "Music_Icon" : "Movie_Icon")
                fileType: ext
                durationText: duration > 0 && kind !== "image" ? root.clock(duration) : ""
                roomForDuration: showDuration
                label: name
                current: root.playingHere && root.playlist.currentIndex === playlistRow
                actionText: "✕"
                onTapped: root.itemTapped(tile.playlistRow)
                onActionClicked: root.playlist.remove(tile.playlistRow)
                onHeld: (x, y) => itemActions.openFor(tile.source, tile.name, tile.playlistRow,
                                                      tile, x, y)
            }

            lineDelegate: MediaLine {
                id: line

                required property int tileWidth
                required property int sourceRow
                required property int playlistRow
                required property url source
                required property string name
                required property string kind
                required property url thumbnail
                required property real duration
                required property string ext

                width: tileWidth
                mediaSource: source
                thumbnailUrl: thumbnail
                preview: root.preview
                previewable: kind === "video"
                icon: Images.iconSource(kind === "audio" ? "Music_Icon" : "Movie_Icon")
                fileType: ext
                durationText: duration > 0 && kind !== "image" ? root.clock(duration) : ""
                label: name
                current: root.playingHere && root.playlist.currentIndex === playlistRow
                actionText: "✕"
                // Not while searching: the entries between are hidden.
                handle: true
                handleEnabled: searchField.text === ""
                onDraggingChanged: list.raisedSourceRow = dragging ? sourceRow : -1
                onDropped: distance => {
                    const steps = Math.round(distance / (line.height + list.spacing))
                    const to = Math.max(0, Math.min(root.playlist.count - 1,
                                                    line.playlistRow + steps))
                    root.playlist.move(line.playlistRow, to)
                }
                onTapped: root.itemTapped(line.playlistRow)
                onActionClicked: root.playlist.remove(line.playlistRow)
                onHeld: (x, y) => itemActions.openFor(line.source, line.name, line.playlistRow,
                                                      line, x, y)
            }

            Label {
                anchors.centerIn: parent
                visible: root.playlist.count === 0
                text: qsTr("Nothing to play yet")
                color: Config.secondaryTextColor
                font.pixelSize: 15
            }
        }
    }
}
