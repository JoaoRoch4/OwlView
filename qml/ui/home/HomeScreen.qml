// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQml.Models
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The home screen (README §0): over the player when the app opens, and when
// Back leaves the player. For you, Folders (then a folder's files) and
// Playlists in the side rail, a search of all the media at the top. HomeFeed and
// the playlists (C++) say what it lists; it passes the taps on: a medium to
// play, a playlist to play, the storage to browse, a folder for the playlist,
// and the windows the side rail (HomeRail) names: the player, the drawers,
// the link, the settings. The top line has the list's sort, view and
// titles (HomeTools, HomeFeed's), and goes and comes back with the rail.
Rectangle {
    id: root

    required property HomeFeed feed
    required property PlaylistLibrary library
    // The lists that are always there, shown first in Playlists. Not
    // "lists": Main.qml's binding would read this property, not its id.
    property MediaLists mediaLists: null
    // The item menu's actions (Main.qml's FileActions), as in the drawers.
    required property FileActions fileActions
    // The scenes a held video's picture shows (Main.qml's ScenePreview).
    property ScenePreview preview: null
    // Its tabs (Tabs, C++; the rail draws them): For you, Folders,
    // Playlists.
    readonly property HomeTabs tabs: HomeTabs {}
    // Which is on show: "foryou", "folders" or "playlists".
    readonly property string tab: root.tabs.current
    // The folder open in Folders (one of HomeFeed.folders), while inFolder: a
    // value type can't be null.
    property homeFolder folder
    // A folder open: its files in HomeFeed.folderFiles (showFolder).
    property bool inFolder: false
    property bool searching: false
    // The folder open, as Back's history names it (BackPlace.folder, its
    // URL); empty for none.
    readonly property string folderKey: root.inFolder ? root.folder.url.toString() : ""
    readonly property string searchText: field.text
    readonly property bool railExpanded: rail.expanded
    // Where the list on show is, from its top (its scrolled(y)), for Back's
    // history (BackStack): held at the place reopen() brings back until the
    // list is there again.
    property real scrollY: root.listTopY
    // Any y above a list's top margin: its top (ScrollGoal clamps it).
    readonly property real listTopY: -100000
    // reopen()'s scroll, still to give the list once it is made.
    property bool restoring: false
    property real restoreY: 0
    // Something back() takes: the open rail, the search, a folder, a tab
    // other than For you.
    readonly property bool canGoBack: rail.expanded || root.searching || root.inFolder
                                      || root.tab !== "foryou"
    readonly property bool landscape: width > height
    // For the rail's badges and its Conversions (Android only).
    property int downloadsActive: 0
    property int conversionsActive: 0
    property bool conversionsAvailable: false
    // Something loaded in the player: the rail's "Now playing".
    property bool canResume: false
    // Files across in the grids (HomeMediaView): Double row two tiles (five
    // in landscape), List one column of lines (two); Masonry is the Image
    // Board Helper's, as many columns as fit.
    readonly property int gridColumns: root.landscape ? 5 : 2
    readonly property int lineColumns: root.landscape ? 2 : 1
    // What the top line keeps of the list's top while it shows: the list
    // runs under it (2026-11-20).
    readonly property real listTop: root.topLineRoom * topHide.shown
    // The top line's room at its fullest: the search's field and its
    // filters under its buttons while searching.
    readonly property real topLineRoom: root.searching ? 56 + root.fieldRoom + root.filterRoom
                                                       : 56
    // The search's field, on a row of its own under the buttons, and the gap
    // under it: beside them it got a sliver of the phone's width (the user's
    // print of 2026-12-14: "o campo esta extremamente estreito coloque em
    // uma coluna separada").
    readonly property real fieldRoom: 48
    // The search's filter row (kind, least terms) and the gap under it.
    readonly property real filterRoom: 42
    // Each change brings the list on show back to its top: a tap on the
    // rail's tab already on show (the user's request, 2026-11-20).
    property int toTopCount: 0

    // Home's own place changed (a tab, a folder, the search or its text):
    // UiMain reports it to Back's history.
    signal placeChanged()
    signal mediaChosen(url source)
    // The search's results as a new playlist, named after the search.
    signal saveResultsChosen(list<url> sources, string name)
    signal playlistChosen(int row)
    // A playlist's drawer asked for (its "open" on the rail).
    signal playlistOpened(int row)
    // A fixed list's tab ("history", "online", "device") to show in the
    // playlist drawer.
    signal listOpened(string tab)
    signal browseStorage()
    // "Add this folder": to the playlist on show (PlayerSession::addFolder).
    signal folderToPlaylist(url folder)
    // "player", "playlist", "files", "downloads", "conversions", "link",
    // "settings", "info" or "quit".
    signal windowChosen(string key)

    // addFolder() is over (PlayerSession.folderAdded): said here, over the
    // home screen, as the file browser says it.
    // Every file of the list on show, for "Select all" (SelectionBar): the
    // search's, a folder's or the whole gallery's, shown yet or not.
    function shownFiles(): list<url> {
        if (root.searching)
            return root.feed.searchResults.allSources()
        if (root.inFolder)
            return root.feed.folderFiles.allSources()
        return root.tab === "foryou" ? root.feed.allMedia.allSources() : []
    }

    // While searching, every result in order, not only the page shown (a
    // tapped one plays on through them, not through its folder); else none.
    function results(): list<url> {
        if (!root.searching)
            return []
        return root.feed.searchResults.allSources()
    }

    // What a medium opened here is one of: the search's results, or, with
    // the player's pages on, the pictures and the videos of the folder or of
    // the whole gallery; none: its folder's files.
    function around(): list<url> {
        if (root.searching || !Preferences.swipePages)
            return root.results()
        if (root.inFolder)
            return root.feed.folderFiles.viewableSources()
        return root.tab === "foryou" ? root.feed.allMedia.viewableSources() : []
    }

    function folderAdded(folderName: string, count: int, playlist: string) {
        toast.show(count === 1 ? qsTr("1 file from %1 added to “%2”").arg(folderName).arg(playlist)
                               : qsTr("%1 files from %2 added to “%3”").arg(count)
                                     .arg(folderName).arg(playlist))
    }

    // "Show this folder alone" from a folder's menu: open in Folders.
    // Whether the feed has it.
    function openFolderAt(url: url): bool {
        const folders = root.feed.folders
        for (let i = 0; i < folders.length; ++i) {
            if (folders[i].url === url) {
                root.closeSearch()
                root.tabs.current = "folders"
                root.folder = folders[i]
                root.inFolder = true
                return true
            }
        }
        return false
    }

    // Home as Back's history left it (BackStack, the user's request of
    // 2026-12-16: "ele tem que voltar para onde ele estava"): place's tab,
    // folder and search, its list scrolled back to where it was. A folder
    // gone from the feed leaves its tab on the folders.
    function reopen(place: backPlace): void {
        root.restoring = true
        root.restoreY = place.scroll
        root.scrollY = place.scroll
        rail.expanded = false
        const tab = place.home !== "" ? place.home : "foryou"
        if (root.tab !== tab)
            root.tabs.current = tab
        if (place.folder === "" || (root.folderKey !== place.folder
                                    && !root.openFolderAt(place.folder)))
            root.inFolder = false
        if (!place.searching) {
            root.closeSearch()
        } else if (!root.searching || field.text !== place.search) {
            // The results again, without the keyboard openSearch() brings.
            root.feed.searchFor(place.search)
            root.searching = true
            field.text = place.search
        }
        Qt.callLater(root.settleScroll)
    }

    // reopen()'s scroll to the list on show, once there is one.
    function settleScroll(): void {
        if (!root.restoring || listLoader.item === null)
            return
        root.restoring = false
        const media = listLoader.item as HomeMediaView
        if (media !== null) {
            media.scrollTo(root.restoreY)
            return
        }
        const folders = listLoader.item as HomeFolders
        if (folders !== null) {
            folders.scrollTo(root.restoreY)
            return
        }
        const playlists = listLoader.item as HomePlaylists
        if (playlists !== null)
            playlists.scrollTo(root.restoreY)
    }

    // The list on show scrolled: Home's top line follows, and Back's
    // history keeps where it is (not while reopen() takes it back).
    function listScrolled(y: real): void {
        topHide.follow(y)
        if (!root.restoring)
            root.scrollY = y
    }

    // Android's Back on the open rail: it folds. Whether it was open.
    function closeRail(): bool {
        if (!rail.expanded)
            return false
        rail.expanded = false
        return true
    }

    onTabChanged: root.placeChanged()
    onFolderKeyChanged: root.placeChanged()
    onSearchingChanged: root.placeChanged()
    onSearchTextChanged: {
        if (root.searching)
            root.placeChanged()
    }

    function show(tab: string) {
        root.tabs.current = tab
        root.inFolder = false
        root.closeSearch()
    }

    Connections {
        target: root.tabs

        // Another tab: out of the search.
        function onCurrentChanged(): void {
            root.closeSearch()
        }

        // The tab on show again: out of its folder (the design's), else
        // back to the top of its list; out of the search either way.
        function onReselected(key: string): void {
            if (root.inFolder)
                root.inFolder = false
            else
                ++root.toTopCount
            root.closeSearch()
        }
    }

    // Home's own way back (its top line's arrow): out of the search, else
    // out of the folder, else back to For you (the user's request of
    // 2026-11-23: "faz o voltar sempre retornar pra home foryou antes de
    // fechar"); false on For you with nothing open. Android's Back goes
    // through Back's history instead (UiMain.back, BackStack), which also
    // brings back the scroll.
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
        if (root.tab !== "foryou") {
            root.show("foryou")
            return true
        }
        return false
    }

    // Everything at first (the design's), then what the text finds, in
    // HomeFeed.searchResults.
    function openSearch() {
        root.feed.searchFor("")
        root.searching = true
        field.forceActiveFocus()
        Keyboard.show()
    }

    function closeSearch() {
        if (!root.searching)
            return
        saved.ranCurrent()
        root.searching = false
        field.clear()
        Keyboard.hide()
        root.feed.endSearch()
    }

    // The tags window, from the bar's text (# while searching) or empty
    // (the rail's Tags).
    function openTags(barText: string): void {
        tagWindow.openWith(barText)
    }

    // The tags window's Search, or tags of an info window: the query in the
    // bar, the search open, its results in full view (no keyboard, no
    // suggestions over them). Tags are terms: the literal search, one phrase,
    // would find none.
    function searchTags(text: string): void {
        if (!root.searching)
            root.openSearch()
        if (root.feed.minTerms === 0)
            root.feed.minTerms = 1
        field.text = text
        field.cursorPosition = text.length
        field.focus = false
        Keyboard.hide()
    }

    // A saved search back in the bar, with its filters.
    function runSaved(search: savedSearch) {
        field.text = search.text
        field.cursorPosition = search.text.length
        root.feed.searchKind = search.kind
        root.feed.minTerms = search.minTerms
        saved.ranCurrent()
    }

    // A saved search as ⌄ lists it: its text, then the filters it keeps.
    function describe(search: savedSearch): string {
        let line = search.text
        if (search.kind !== "")
            line += (line === "" ? "" : " · ") + kindMenu.labelOf(search.kind)
        if (search.minTerms === 0)
            line += " · " + qsTr("Literal")
        else if (search.minTerms > 1)
            line += " · " + qsTr("At least %n term(s)", "", search.minTerms)
        return line
    }

    // The recent searches and the favourites (searches.json), and the one
    // the bar holds now.
    SavedSearches {
        id: saved

        current.text: field.text
        current.kind: root.feed.searchKind
        current.minTerms: root.feed.minTerms
    }

    // The folder's files in HomeFeed.folderFiles while it is open.
    onInFolderChanged: {
        if (root.inFolder)
            root.feed.showFolder(root.folder.url)
        else
            root.feed.showFolder("")
    }

    color: Config.mainColor

    // Hidden: its rows went with the Loader; what Qt and the heap still hold
    // goes back too, as the drawers do. Shown again: its top line too.
    onVisibleChanged: {
        if (!visible)
            MemoryCare.release(root.Window.window)
        else
            topHide.wake()
    }

    // Taps stay on the home screen, away from the player under it.
    MouseArea {
        anchors.fill: parent
    }

    Timer {
        id: searchTimer

        readonly property SearchPaceAnim anim: SearchPaceAnim {}

        interval: searchTimer.anim.waitDuration
        onTriggered: {
            if (root.searching)
                root.feed.searchFor(field.text)
        }
    }

    // The top line's coming and going (IdleHide, as the drawers' headers):
    // a finger on Home (RailSwipe's) holds it, as does a menu of it or the
    // search; Home showing again brings it back.
    IdleHide {
        id: topHide

        touching: rail.touching
        held: tools.menuOpen || root.searching
    }

    // The light's glow on the ground, under everything (the Vulkanic
    // Ashes' light, 2026-11-20; from the lamp's corner, the top right,
    // since 2026-11-28).
    // The feed learns how the screen stands: Two columns only upright.
    Binding {
        target: root.feed
        property: "upright"
        value: !root.landscape
    }

    GroundLight {
        anchors.fill: parent
    }

    // The whole width: the rail floats over it, folded too (the user's
    // request, 2026-11-20: the mini rail on top, not pushing the rest
    // aside), its glass blurring what runs under it; the grids never lay
    // out again as it comes and goes. The list runs under the top line,
    // which floats over it as glass: the list keeps listTop free at its top
    // for it.
    Item {
        id: content

        anchors.fill: parent
        anchors.topMargin: root.SafeArea.margins.top * Preferences.screenRoom
        anchors.bottomMargin: root.SafeArea.margins.bottom * Preferences.screenRoom
        anchors.leftMargin: root.SafeArea.margins.left * Preferences.screenRoom
        anchors.rightMargin: root.SafeArea.margins.right * Preferences.screenRoom

        // The depth: deeper away from the lamp (Shade), on the ground under
        // the list, never over its tiles: a thumbnail shows its picture as it
        // is (the user, 2026-12-20: "o efeito de iluminação tá escurecendo as
        // thumbnails ... a thumbnail não pode ter efeito de iluminação").
        EasedShade {
            objectName: "homeDepthShade"
            anchors.fill: parent
            from: 0
            to: 0.45
        }

        // Only while shown: hidden, its pictures go (the player needs the
        // memory more).
        Loader {
            id: listLoader

            objectName: "homeList"
            anchors.fill: parent
            active: root.visible
            // A new list starts at its top, unless reopen() takes it back.
            onLoaded: {
                if (root.restoring)
                    root.settleScroll()
                else
                    root.scrollY = root.listTopY
            }
            sourceComponent: root.searching ? searchGrid
                           : root.tab === "foryou" ? forYou
                           : root.tab === "playlists" ? playlistList
                           : root.inFolder ? folderGrid : folderList
        }

        // The top line, glass over the list: a second after the last touch
        // it slides up and out, its blur, sheen and shadow along; a pull
        // down at the list's top brings it back (topHide). The rail goes and
        // comes back on its own (the user's request, 2026-11-20: a swipe
        // sideways brought both).
        Item {
            id: topLine

            width: parent.width
            height: root.topLineRoom
            y: -height * (1 - topHide.shown)
            visible: topHide.shown > 0

            GlassSurface {
                anchors.fill: parent
                backdrop: listLoader
                draw: DrawBar {}
                shown: topHide.shown
            }

            RowLayout {
                id: topRow

                anchors.left: parent.left
                anchors.right: parent.right
                height: 56
                // Clear of the folded rail floating over its left end.
                anchors.leftMargin: 16 + rail.restWidth
                anchors.rightMargin: 4
                spacing: 4
                opacity: topHide.shown

                CircleButton {
                    visible: root.searching || root.inFolder
                    Layout.leftMargin: -12
                    source: "../icons/arrow-left.svg"
                    iconSize: 24
                    Accessible.name: qsTr("Back")
                    onClicked: root.back()
                }

                // The tab's title; while searching, empty (no room for a word
                // beside the search's buttons), it only keeps them at the
                // right end, the field on its row under them.
                Label {
                    Layout.fillWidth: true
                    text: root.searching ? ""
                        : root.tab === "foryou" ? qsTr("For you")
                        : root.tab === "playlists" ? qsTr("Playlists")
                        : root.inFolder ? root.folder.name : qsTr("Folders")
                    color: DisplayText.color
                    font: DisplayText.font
                    elide: Text.ElideRight
                }

                // ☆: the bar's search a favourite (lit), or no more one.
                CircleButton {
                    objectName: "searchFavorite"
                    visible: root.searching
                    enabled: saved.currentKeepable
                    opacity: saved.currentKeepable ? 1 : 0.38
                    source: "../icons/star.svg"
                    active: saved.currentFavorite
                    Accessible.name: saved.currentFavorite ? qsTr("Remove from favorites")
                                                           : qsTr("Add to favorites")
                    onClicked: saved.toggleCurrent()
                }

                // #: the tags window, with the bar's tags marked.
                CircleButton {
                    objectName: "searchTags"
                    visible: root.searching
                    source: "../icons/tag.svg"
                    Accessible.name: qsTr("Tags")
                    onClicked: root.openTags(field.text)
                }

                // The list's sort, view, titles and "Add this folder" (design B).
                HomeTools {
                    id: tools

                    feed: root.feed
                    listTools: root.searching || root.tab === "folders" || root.tab === "foryou"
                    inFolder: root.inFolder && !root.searching
                    searching: root.searching
                    onAddFolder: root.folderToPlaylist(root.folder.url)
                    onSaveResults: root.saveResultsChosen(root.results(), root.searchText)
                }

                CircleButton {
                    objectName: "homeSearchButton"
                    visible: !root.searching
                    source: "../icons/search.svg"
                    Accessible.name: qsTr("Search")
                    onClicked: root.openSearch()
                }
            }

            // The search's field, the whole width under the buttons, from
            // the title's left edge.
            SearchBox {
                id: field

                objectName: "homeSearchField"
                visible: root.searching
                anchors.left: topRow.left
                anchors.right: parent.right
                anchors.rightMargin: 16
                y: 56
                opacity: topHide.shown
                glyph: false
                hint: qsTr("Search all media")
                onTextChanged: searchTimer.restart()
                // Enter keeps it among the recent ones.
                onAccepted: saved.ranCurrent()
                // Esc closes the suggestions first, then the search.
                Keys.onEscapePressed: (event) => {
                    if (tagHints.shown)
                        tagHints.dismiss()
                    else
                        root.closeSearch()
                }
            }

            // What the search keeps (HomeFeed.searchKind, minTerms), under
            // the field, from its left edge; the order stays the sort menu's.
            Row {
                x: field.x
                y: 56 + root.fieldRoom
                spacing: 8
                visible: root.searching
                opacity: topHide.shown

                FilterChip {
                    id: kindChip

                    objectName: "searchKind"
                    text: kindMenu.labelOf(root.feed.searchKind)
                    set: root.feed.searchKind !== ""
                    onClicked: kindMenu.popup(kindChip, 0, kindChip.height)

                    SmoothMenu {
                        id: kindMenu

                        // The chip's word for a kind ("" every kind).
                        function labelOf(kind: string): string {
                            return kind === "image" ? qsTr("Images")
                                 : kind === "video" ? qsTr("Videos")
                                 : kind === "gif" ? qsTr("GIFs")
                                 : kind === "animated" ? qsTr("Animated")
                                 : qsTr("All")
                        }

                        MenuItem {
                            objectName: "searchKind-all"
                            text: kindMenu.labelOf("")
                            checkable: true
                            checked: root.feed.searchKind === ""
                            onTriggered: root.feed.searchKind = ""
                        }
                        MenuItem {
                            objectName: "searchKind-image"
                            text: kindMenu.labelOf("image")
                            checkable: true
                            checked: root.feed.searchKind === "image"
                            onTriggered: root.feed.searchKind = "image"
                        }
                        MenuItem {
                            objectName: "searchKind-video"
                            text: kindMenu.labelOf("video")
                            checkable: true
                            checked: root.feed.searchKind === "video"
                            onTriggered: root.feed.searchKind = "video"
                        }
                        MenuItem {
                            objectName: "searchKind-gif"
                            text: kindMenu.labelOf("gif")
                            checkable: true
                            checked: root.feed.searchKind === "gif"
                            onTriggered: root.feed.searchKind = "gif"
                        }
                        MenuItem {
                            objectName: "searchKind-animated"
                            text: kindMenu.labelOf("animated")
                            checkable: true
                            checked: root.feed.searchKind === "animated"
                            onTriggered: root.feed.searchKind = "animated"
                        }
                    }
                }

                FilterChip {
                    id: termsChip

                    objectName: "searchMinTerms"
                    // 0 is the literal search: the bar's text exactly as
                    // typed, one term (the user, 2026-12-18).
                    text: root.feed.minTerms === 0
                          ? qsTr("Literal")
                          : qsTr("At least %n term(s)", "", root.feed.minTerms)
                    set: root.feed.minTerms !== 1
                    onClicked: termsMenu.popup(termsChip, 0, termsChip.height)

                    SmoothMenu {
                        id: termsMenu

                        MenuItem {
                            objectName: "searchMinTerms-literal"
                            text: qsTr("Literal")
                            checkable: true
                            checked: root.feed.minTerms === 0
                            onTriggered: root.feed.minTerms = 0
                        }

                        MenuItem {
                            objectName: "searchMinTerms-1"
                            text: qsTr("At least %n term(s)", "", 1)
                            checkable: true
                            checked: root.feed.minTerms === 1
                            onTriggered: root.feed.minTerms = 1
                        }
                        MenuItem {
                            objectName: "searchMinTerms-2"
                            text: qsTr("At least %n term(s)", "", 2)
                            checkable: true
                            checked: root.feed.minTerms === 2
                            onTriggered: root.feed.minTerms = 2
                        }
                        MenuItem {
                            objectName: "searchMinTerms-3"
                            text: qsTr("At least %n term(s)", "", 3)
                            checkable: true
                            checked: root.feed.minTerms === 3
                            onTriggered: root.feed.minTerms = 3
                        }
                        MenuItem {
                            objectName: "searchMinTerms-4"
                            text: qsTr("At least %n term(s)", "", 4)
                            checkable: true
                            checked: root.feed.minTerms === 4
                            onTriggered: root.feed.minTerms = 4
                        }
                        MenuItem {
                            objectName: "searchMinTerms-5"
                            text: qsTr("At least %n term(s)", "", 5)
                            checkable: true
                            checked: root.feed.minTerms === 5
                            onTriggered: root.feed.minTerms = 5
                        }
                    }
                }

                // ⌄: the favourites, then the recent searches; a tap runs
                // one again.
                FilterChip {
                    id: savedChip

                    objectName: "savedSearches"
                    glyph: "../icons/history.svg"
                    visible: saved.listed.length > 0
                    Accessible.name: qsTr("Saved searches")
                    onClicked: savedMenu.popup(savedChip, 0, savedChip.height)

                    SmoothMenu {
                        id: savedMenu

                        Instantiator {
                            model: saved.listed
                            delegate: MenuItem {
                                required property int index
                                required property savedSearch modelData

                                objectName: "savedSearch-" + index
                                text: root.describe(modelData)
                                icon.source: saved.isFavorite(modelData) ? "../icons/star.svg"
                                                                         : "../icons/history.svg"
                                onTriggered: root.runSaved(modelData)
                            }
                            onObjectAdded: (index, object) => savedMenu.insertItem(index, object as MenuItem)
                            onObjectRemoved: (index, object) => savedMenu.removeItem(object as MenuItem)
                        }
                    }
                }
            }

            BarShadow {
                anchors.top: parent.bottom
                width: parent.width
                shown: topHide.shown
            }
        }

        // The tags for the word being typed, under the top line, as wide as
        // the bar; a tap puts one in the bar (TagSuggestions, the whole
        // database's).
        TagSuggestionList {
            id: tagHints

            x: field.x
            y: topLine.y + topLine.height
            width: field.width
            active: root.searching && field.activeFocus
            backdrop: listLoader
            suggestions: TagSuggestions {
                text: field.text
            }
            onPicked: (text) => {
                field.text = text
                field.cursorPosition = text.length
            }
        }
    }

    // The rail's shadow, and a tap on the content folding it (no veil:
    // docs/design.md).
    RailShade {
        anchors.fill: parent
        rail: rail
    }

    HomeRail {
        id: rail

        x: root.SafeArea.margins.left * Preferences.screenRoom
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        tabs: root.tabs
        held: tools.menuOpen
        backdrop: content
        topInset: root.SafeArea.margins.top * Preferences.screenRoom
        bottomInset: root.SafeArea.margins.bottom * Preferences.screenRoom
        downloadsActive: root.downloadsActive
        conversionsActive: root.conversionsActive
        conversionsAvailable: root.conversionsAvailable
        canResume: root.canResume
        onChosen: (key) => {
            if (key === "search") {
                root.openSearch()
                return
            }
            if (key === "tags") {
                root.openTags("")
                return
            }
            // The tabs go to Tabs (onReselected above); the rest opens
            // something.
            root.windowChosen(key)
        }
    }

    // A finger sideways anywhere pulls the rail; not on For you's rows,
    // which scroll, nor while a held thumbnail previews.
    RailSwipe {
        anchors.fill: parent
        rail: rail
        content: content
        blocked: root.preview !== null && root.preview.source.toString() !== ""
    }

    // Every tag of the library; Search puts its query in the bar.
    TagWindow {
        id: tagWindow

        onSearchFor: (text) => root.searchTags(text)
    }

    // Over the content, as the file browser's.
    Toast {
        id: toast
    }

    // The menu a held tile or folder opens (the drawers' own): rename, move
    // to the trash, cut, copy, info…
    ItemActions {
        id: itemActions

        fileActions: root.fileActions
        onFolderAlone: (folder) => root.openFolderAt(folder)
    }

    // A file renamed, moved, removed or pasted: the lists walk the storage
    // again at once (refresh() would wait 30 s); once for many at a time
    // (Qt.callLater, 2026-12-24).
    function walkAgain(): void {
        root.feed.rescan()
    }

    Connections {
        target: root.fileActions

        function onMoved(from: url, to: url) {
            Qt.callLater(root.walkAgain)
        }

        function onRemoved(url: url) {
            Qt.callLater(root.walkAgain)
        }

        function onPasted(folder: url) {
            root.feed.rescan()
        }
    }

    Component {
        id: forYou

        HomeForYou {
            feed: root.feed
            topInset: root.listTop
            toTopCount: root.toTopCount
            onPulledDown: topHide.reveal()
            onScrolled: (y) => root.listScrolled(y)
            landscape: root.landscape
            columns: root.gridColumns
            lineColumns: root.lineColumns
            preview: root.preview
            onChosen: (source) => root.mediaChosen(source)
            onHeld: (source, name, item, x, y) => itemActions.openFor(source, name, -1, item, x, y)
            onBrowse: root.browseStorage()
        }
    }

    Component {
        id: folderList

        HomeFolders {
            feed: root.feed
            topInset: root.listTop
            toTopCount: root.toTopCount
            onPulledDown: topHide.reveal()
            onScrolled: (y) => root.listScrolled(y)
            onOpened: (folder) => {
                root.folder = folder
                root.inFolder = true
            }
            onBrowse: root.browseStorage()
            onHeld: (source, name, item, x, y) => itemActions.openFor(source, name, -1, item, x, y)
        }
    }

    Component {
        id: folderGrid

        HomeMediaView {
            feed: root.feed
            topInset: root.listTop
            toTopCount: root.toTopCount
            onPulledDown: topHide.reveal()
            onScrolled: (y) => root.listScrolled(y)
            stream: root.feed.folderFiles
            columns: root.gridColumns
            lineColumns: root.lineColumns
            title: root.folder.summary
            emptyText: qsTr("Nothing matches")
            preview: root.preview
            onChosen: (source) => root.mediaChosen(source)
            onHeld: (source, name, item, x, y) => itemActions.openFor(source, name, -1, item, x, y)
        }
    }

    Component {
        id: searchGrid

        HomeMediaView {
            objectName: "searchGrid"
            feed: root.feed
            topInset: root.listTop
            toTopCount: root.toTopCount
            onPulledDown: topHide.reveal()
            onScrolled: (y) => root.listScrolled(y)
            stream: root.feed.searchResults
            columns: root.gridColumns
            lineColumns: root.lineColumns
            // The two groups when both have media: the title's, then the tags'.
            title: root.feed.titleMatches > 0
                   && root.feed.titleMatches < root.feed.searchResults.total
                   ? qsTr("%1 by title · %2 by tags").arg(root.feed.titleMatches)
                         .arg(root.feed.searchResults.total - root.feed.titleMatches)
                   : root.feed.searchResults.total === 1
                     ? qsTr("1 result") : qsTr("%1 results").arg(root.feed.searchResults.total)
            emptyText: qsTr("Nothing matches")
            preview: root.preview
            // What was searched to find it is kept among the recent ones.
            onChosen: (source) => {
                saved.ranCurrent()
                root.mediaChosen(source)
            }
            onHeld: (source, name, item, x, y) => itemActions.openFor(source, name, -1, item, x, y)
        }
    }

    Component {
        id: playlistList

        HomePlaylists {
            library: root.library
            feed: root.feed
            topInset: root.listTop
            toTopCount: root.toTopCount
            onPulledDown: topHide.reveal()
            onScrolled: (y) => root.listScrolled(y)
            lists: root.mediaLists
            onListOpened: (tab) => root.listOpened(tab)
            onChosen: (row) => root.playlistChosen(row)
            onOpened: (row) => root.playlistOpened(row)
        }
    }

    // A chip of the search's filter row: its value and a chevron, lit while
    // it holds anything but the default (set); a tap opens its menu.
    component FilterChip: AbstractButton {
        id: chip

        property bool set: false
        // An icon before the value (a chip with no text shows only it).
        property url glyph

        height: 30
        leftPadding: 10
        rightPadding: 6
        contentItem: Row {
            spacing: 4

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: chip.glyph.toString() !== ""
                source: chip.glyph
                size: 18
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                visible: chip.text !== ""
                text: chip.text
                color: ChipText.color
                font: ChipText.font
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                source: "../icons/chevron-down.svg"
                size: 16
            }
        }
        background: Rectangle {
            radius: 4
            color: chip.down ? Config.pressedColor
                 : chip.set ? Config.activeColor : Config.fieldColor
        }
    }
}
