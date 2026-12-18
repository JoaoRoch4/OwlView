// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import MediaControls
import io.qt.filenameprovider

// The playlist drawer (the Claude Design handoff's 2a and 4a): from the right
// edge in portrait, the whole screen in landscape. One header line (back, the
// title, loop, search, sort, view, clear, add), the search under it when
// open, and the entries as frames at their pictures' shape (TileLayout) in
// the view picked: Masonry (a feed in portrait, rows of two at most in
// landscape), Double row (two side by side) or List; only List has the ≡
// handles that reorder. It shows the C++ list
// on show (MediaLists.shownList: the history, the online list or a playlist,
// filtered by PlaylistSearch) and passes the user's taps on. The header
// offers what that list allows (MediaList's reorderable, clearable,
// addable); a playlist's entries close with ✕, the history's and the online
// list's go to a playlist with +.
MediaDrawer {
    id: root

    // The list on show, and every list (the tabs).
    required property MediaList list
    required property MediaLists lists
    // The list as a playlist (sort, the kept scroll), else null.
    readonly property PlaylistModel playlist: root.list as PlaylistModel
    // What plays (PlayerSession.queue) and its current entry: marked here
    // by its row when this list is the queue, else by its source.
    property PlayQueue queue: null
    property url currentSource
    readonly property bool playingHere: root.queue !== null && root.queue === root.list
    // Links wear 🌐 (the history: in the online list they all are links).
    property bool markLinks: false
    required property ScenePreview preview
    // What a held entry offers (the item menu).
    required property FileActions fileActions
    // PlayerSession.LoopMode; a tap on its button asks for the next one.
    property int loopMode: PlayerSession.LoopOff

    signal itemTapped(int index)
    // The + of an entry of the history or the online list.
    signal addToPlaylistTapped(url source)
    // The "add" button: the file browser opens.
    signal addTapped()
    // "Add folder": the file browser on Movies, to tap + on a folder.
    signal addFolderTapped()
    // 🗄: every playlist, to show one or make one (PlaylistsDialog).
    signal playlistsTapped()
    signal loopTapped()
    // "Save results as a playlist": a new playlist named after the search,
    // holding its results as shown (the user, 2026-12-18).
    signal saveResultsTapped(list<url> sources, string name)

    // The sort menu's pick: a playlist reorders itself, a fixed list keeps
    // the order (PlaylistSearch).
    function sortBy(key: int, ascending: bool): void {
        if (root.playlist !== null)
            root.playlist.sort(key, ascending)
        else
            search.sortBy(key, ascending)
    }

    // The list's sources in the order shown, the search aside: what plays
    // after a tapped entry follows it (Main.qml).
    function shownOrder(): list<url> {
        return search.orderedSources()
    }

    // Whether a search is on: a tapped result then plays the results only.
    function searching(): bool {
        return searchField.text !== ""
    }

    // The search's results as shown: what plays after a tapped result.
    function results(): list<url> {
        return search.shownSources()
    }

    // The current entry's row in this list; -1 when it isn't in it.
    function currentRow(): int {
        if (root.playingHere)
            return root.queue.currentIndex
        return root.currentSource.toString() === "" ? -1 : root.list.indexOf(root.currentSource)
    }

    function isCurrent(row: int, source: url): bool {
        return root.playingHere ? root.queue.currentIndex === row
                                : root.currentSource.toString() !== ""
                                  && source.toString() === root.currentSource.toString()
    }

    // The entry playing, in the middle of the list.
    function showCurrent(): void {
        tiles.centerSourceRow(searchField.text === "" ? root.currentRow() : -1)
    }

    // A drawer from the right edge, as the file browser is from the left:
    // the whole screen (the user's request of 2026-11-16; 90 % of it in
    // portrait until then). Its leading edge rounds only while it slides.
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    x: !parent ? 0 : parent.width - width * (1 - slideOut)
    visible: slideOut < 1
    radius: landscape || slideOut === 0 ? 0 : 16
    topRightRadius: 0
    bottomRightRadius: 0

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
        const current = root.currentRow()
        const moved = current >= 0 && root.seenCurrent !== -2 && current !== root.seenCurrent
        root.seenCurrent = current
        if (!moved && !searching && root.playlist !== null
                && tiles.showSourceRow(root.playlist.viewTop))
            return
        if (moved)
            root.showCurrent()
        else
            tiles.showTop()  // Nothing kept yet: the top.
    }

    // The list's place, kept with the playlist (saved) only when an entry is
    // opened from it, never as it scrolls (the user's choice of 2026-11-20,
    // after AutorTodo's "o cursor te leva para o último item": a tab coming
    // in still had the last tab's scroll, clamped to its end, and saved
    // that); not a search's.
    function keepPlace(): void {
        if (searchField.text !== "" || root.playlist === null)
            return
        const row = tiles.topSourceRow()
        if (row >= 0)
            root.playlist.viewTop = row
    }

    // Closed: its pictures went with its rows (TileLayout.active); what Qt
    // and the heap still hold goes back too (the user's request).
    onVisibleChanged: {
        if (visible) {
            root.placePending = true
        } else {
            root.seenCurrent = root.list ? root.currentRow() : -2
            MemoryCare.release(root.Window.window)
        }
    }

    // Another tab: its own place.
    onListChanged: {
        root.seenCurrent = -2
        root.placePending = root.visible
    }

    Connections {
        target: layout

        function onLaidOut() {
            if (!root.placePending || !root.list)
                return
            root.placePending = false
            root.place()
        }
    }

    // Not while a finger moves it: then it follows the finger.
    Behavior on slideOut {
        enabled: !root.dragging

        NumberAnimation {
            id: playlistSlide

            // Opening it eases out; closing, it gathers speed as it leaves
            // (easing-exit). The timing is WindowSlideAnim's (Animations).
            readonly property WindowSlideAnim anim: WindowSlideAnim {}

            duration: playlistSlide.anim.durationFor(root.open)
            easing: playlistSlide.anim.curveFor(root.open)
        }
    }

    // The menu a held entry opens.
    ItemActions {
        id: itemActions

        fileActions: root.fileActions
        playlist: root.list
    }

    // README §17: grey, not red (the files stay where they are).
    ConfirmDialog {
        id: clearPopup

        question: qsTr("Clear %1?").arg(root.list.title)
        confirmText: qsTr("Clear")
        danger: false
        onConfirmed: root.list.clear()
    }

    // The tags for the word being typed, under the header, as wide as the
    // search, counted among this list's files (PlaylistSearch.scopePaths);
    // a tap puts one in the search.
    TagSuggestionList {
        id: tagHints

        x: (root.width - searchField.width) / 2
        y: root.headerRoom
        width: searchField.width
        active: root.searchOpen && searchField.activeFocus
        backdrop: tiles
        suggestions: TagSuggestions {
            text: searchField.text
            scoped: true
            scope: search.scopePaths
        }
        onPicked: (text) => {
            searchField.text = text
            searchField.cursorPosition = text.length
        }
    }

    // The drawer's body (MediaDrawer's), under its floating header.
    body: [
        TileView {
            id: tiles

            objectName: "drawerTiles"
            // The masonry from one edge of the screen to the other.
            Layout.leftMargin: tiles.masonry ? -root.sideMargin : 0
            Layout.rightMargin: tiles.masonry ? -root.sideMargin : 0
            // A pull down at the top brings the header back.
            onVerticalOvershootChanged: {
                if (verticalOvershoot < -24)
                    root.headerHide.reveal()
            }
            // Where the list is as it scrolls: up brings the header back, down
            // lets it go again (IdleHide.follow, as Home's top line).
            onContentYChanged: root.headerHide.follow(contentY - originY)
            Layout.fillWidth: true
            Layout.fillHeight: true
            topMargin: root.headerRoom
            // A line dragged by its handle keeps the list still.
            interactive: raisedSourceRow < 0
            restoresScroll: false
            layout: TileLayout {
                id: layout

                // The entries that match the search (C++), each with its place
                // in the playlist (listRow), which is what the taps pass on.
                model: PlaylistSearch {
                    id: search

                    list: root.list
                    text: searchField.text
                    // A fixed list's order is kept per tab; a playlist sorts
                    // itself.
                    orderKey: root.playlist === null ? root.lists.shownTab : ""
                }
                // Nothing laid out while the drawer is closed.
                active: root.visible
                width: tiles.width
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
                required property int listRow
                required property url source
                required property string name
                required property int kind
                required property url thumbnail
                required property real duration
                required property real aspect
                required property string ext
                required property bool isLink
                required property int sourceRow

                objectName: "tile" + tile.listRow
                width: tileWidth
                height: tileHeight
                feed: layout.feed && layout.mode === TileLayout.Masonry
                titled: layout.mode !== TileLayout.Square
                mediaSource: source
                thumbnailUrl: thumbnail
                shape: aspect
                preview: root.preview
                previewable: kind === ItemKind.Video
                icon: Images.iconSource(kind === ItemKind.Audio ? "Music_Icon" : "Movie_Icon")
                fileType: ext
                durationText: duration > 0 && kind !== ItemKind.Image ? TimeText.clock(duration) : ""
                roomForDuration: showDuration
                label: name
                current: root.isCurrent(tile.listRow, tile.source)
                online: root.markLinks && tile.isLink
                actionIcon: root.list.addable ? "x" : "plus"
                onTapped: {
                    root.keepPlace()
                    root.itemTapped(tile.listRow)
                }
                onActionClicked: {
                    if (root.list.addable)
                        root.list.remove(tile.listRow)
                    else
                        root.addToPlaylistTapped(tile.source)
                }
                // In the masonry a hold starts a drag (the masonry moves the
                // entry); held still, the item menu, as elsewhere.
                onHeld: (x, y) => {
                    if (!tiles.hold(tile.sourceRow, tile, x, y))
                        itemActions.openFor(tile.source, tile.name, tile.listRow, tile, x, y)
                }

                Connections {
                    target: tiles
                    enabled: tiles.heldItem === tile

                    function onStillHeld(x: real, y: real) {
                        itemActions.openFor(tile.source, tile.name, tile.listRow, tile, x, y)
                    }
                }
            }

            lineDelegate: MediaLine {
                id: line

                required property int tileWidth
                required property int sourceRow
                required property int listRow
                required property url source
                required property string name
                required property int kind
                required property url thumbnail
                required property real duration
                required property string ext
                required property bool isLink

                objectName: "tile" + line.listRow
                width: tileWidth
                mediaSource: source
                thumbnailUrl: thumbnail
                preview: root.preview
                previewable: kind === ItemKind.Video
                icon: Images.iconSource(kind === ItemKind.Audio ? "Music_Icon" : "Movie_Icon")
                fileType: ext
                durationText: duration > 0 && kind !== ItemKind.Image ? TimeText.clock(duration) : ""
                label: name
                current: root.isCurrent(line.listRow, line.source)
                online: root.markLinks && line.isLink
                actionIcon: root.list.addable ? "x" : "plus"
                // Only where the order is the user's; not while searching:
                // the entries between are hidden.
                handle: root.list.reorderable
                handleEnabled: searchField.text === ""
                onDraggingChanged: tiles.raisedSourceRow = dragging ? sourceRow : -1
                onDropped: distance => {
                    const steps = Math.round(distance / (line.height + tiles.spacing))
                    const to = Math.max(0, Math.min(root.list.count - 1,
                                                    line.listRow + steps))
                    root.list.move(line.listRow, to)
                }
                onTapped: {
                    root.keepPlace()
                    root.itemTapped(line.listRow)
                }
                onActionClicked: {
                    if (root.list.addable)
                        root.list.remove(line.listRow)
                    else
                        root.addToPlaylistTapped(line.source)
                }
                onHeld: (x, y) => itemActions.openFor(line.source, line.name, line.listRow,
                                                      line, x, y)
            }

            Label {
                anchors.centerIn: parent
                objectName: "emptyLabel"
                visible: root.list.count === 0
                text: qsTr("Nothing to play yet")
                color: HintText.color
                font: HintText.font
            }
        }
    ]

    // The header's lines (MediaDrawer's header, glass over the body).
    headerItems: [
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
                    source: "../icons/arrow-left.svg"
                    onClicked: root.open = false
                }

                Label {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 40
                    Layout.preferredWidth: implicitWidth
                    leftPadding: 6
                    rightPadding: 6
                    text: qsTr("%1 (%2)").arg(root.list.title).arg(root.list.count)
                    color: StrongNameText.color
                    font: StrongNameText.font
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
                    objectName: "headerSearch"
                    source: "../icons/search.svg"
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

                // Puts the list in order: a playlist reorders itself once
                // (PlaylistModel::sort); a fixed list keeps the order picked
                // (PlaylistSearch), until "Newest first" brings its own back.
                HeaderButton {
                    objectName: "headerSort"
                    source: ControlImages.iconSource("Sort_Icon")
                    enabled: root.list.count > 1 || searchField.text !== ""
                    onClicked: sortMenu.popup()

                    SmoothMenu {
                        id: sortMenu

                        // The search's results as a playlist of their own,
                        // named after the search.
                        MenuItem {
                            objectName: "sortSaveResults"
                            text: qsTr("Save results as a playlist")
                            visible: searchField.text !== ""
                            height: visible ? implicitHeight : 0
                            onTriggered: root.saveResultsTapped(search.shownSources(), searchField.text)
                        }
                        // A fixed list's own order (when another was picked);
                        // "Newest first" by date for a playlist.
                        MenuItem {
                            objectName: "sortOwn"
                            text: qsTr("Newest first")
                            visible: root.playlist === null
                            height: visible ? implicitHeight : 0
                            enabled: search.ordered
                            onTriggered: search.ownOrder()
                        }
                        MenuItem {
                            objectName: "sortNameUp"
                            text: qsTr("Name, A to Z")
                            onTriggered: root.sortBy(MediaList.ByName, true)
                        }
                        MenuItem {
                            objectName: "sortNameDown"
                            text: qsTr("Name, Z to A")
                            onTriggered: root.sortBy(MediaList.ByName, false)
                        }
                        MenuItem {
                            objectName: "sortShortest"
                            text: qsTr("Shortest first")
                            onTriggered: root.sortBy(MediaList.ByDuration, true)
                        }
                        MenuItem {
                            objectName: "sortLongest"
                            text: qsTr("Longest first")
                            onTriggered: root.sortBy(MediaList.ByDuration, false)
                        }
                        MenuItem {
                            objectName: "sortNewest"
                            text: qsTr("Newest first")
                            visible: root.playlist !== null
                            height: visible ? implicitHeight : 0
                            onTriggered: root.sortBy(MediaList.ByDate, false)
                        }
                        MenuItem {
                            objectName: "sortOldest"
                            text: qsTr("Oldest first")
                            onTriggered: root.sortBy(MediaList.ByDate, true)
                        }
                        MenuItem {
                            objectName: "sortLargest"
                            text: qsTr("Largest first")
                            onTriggered: root.sortBy(MediaList.BySize, false)
                        }
                        MenuItem {
                            objectName: "sortSmallest"
                            text: qsTr("Smallest first")
                            onTriggered: root.sortBy(MediaList.BySize, true)
                        }
                        MenuItem {
                            objectName: "sortType"
                            text: qsTr("By type (videos, audio, pictures, links)")
                            onTriggered: root.sortBy(MediaList.ByType, true)
                        }
                        MenuItem {
                            objectName: "sortFolder"
                            text: qsTr("By folder")
                            onTriggered: root.sortBy(MediaList.ByFolder, true)
                        }
                        MenuSeparator {}
                        // A random order, once (shuffle picks what plays
                        // next): a playlist reorders itself; a fixed list
                        // (Device, History, Online) keeps a drawn order
                        // (MediaList.ByRandom), until "Newest first" (the
                        // user, 2026-12-18: "nem aparece embaralhar aí").
                        MenuItem {
                            objectName: "sortScramble"
                            text: qsTr("Scramble")
                            onTriggered: {
                                if (root.playlist !== null)
                                    root.playlist.shuffleOrder()
                                else
                                    search.sortBy(MediaList.ByRandom, true)
                            }
                        }
                        MenuItem {
                            objectName: "sortReverse"
                            text: qsTr("Reverse the order")
                            visible: root.playlist !== null
                            height: visible ? implicitHeight : 0
                            onTriggered: root.playlist.reverse()
                        }
                    }
                }

                // Masonry, Double row, List (a hold offers the three).
                ViewButton {
                    layout: layout
                }

                // Empties the list, once confirmed (not the online list).
                HeaderButton {
                    objectName: "headerBin"
                    visible: root.list.clearable
                    source: ControlImages.iconSource("Trash_Icon")
                    enabled: root.list.count > 0
                    onClicked: clearPopup.open()
                }

                HeaderButton {
                    visible: root.list.addable
                    source: ControlImages.iconSource("Add_folder")
                    onClicked: root.addFolderTapped()
                }

                HeaderButton {
                    objectName: "headerAdd"
                    visible: root.list.addable
                    source: ControlImages.iconSource("Add_file")
                    onClicked: root.addTapped()
                }

                // Every playlist (the user's 2026-11-16 request), from any tab.
                HeaderButton {
                    objectName: "headerPlaylists"
                    source: "../icons/archive.svg"
                    onClicked: root.playlistsTapped()
                }
            }
        },

        PlaylistTabs {
            Layout.fillWidth: true
            // The tab already on show, tapped again: back to the top, the
            // header with it.
            onReselected: {
                tiles.toTop()
                root.headerHide.wake()
            }
            Layout.preferredHeight: 30
            clip: true
            lists: root.lists
        },

        SearchBox {
            id: searchField

            Layout.fillWidth: true
            objectName: "drawerSearchField"
            visible: root.searchOpen
            hint: qsTr("Search %1").arg(root.list.title)
            // Esc closes the suggestions; with none, it goes on.
            Keys.onEscapePressed: (event) => {
                if (tagHints.shown)
                    tagHints.dismiss()
                else
                    event.accepted = false
            }
        }
    ]
}
