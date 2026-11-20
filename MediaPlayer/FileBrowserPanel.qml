// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import QtQuick.Layouts
import MediaControls
import Config
import io.qt.filenameprovider

// The in-app file browser (the Claude Design handoff's 3a and 4d), in place
// of Android's pickers (slow to open): from the left edge in portrait, the
// whole screen in landscape. One header line (back, up, the Files and
// Downloads tabs as icons, a link to open, search, sort, view, add the
// folder, paste), the places (the storage, its usual folders, Termux), and
// the folder on show from FileBrowser (C++): its folders open in place, their
// files right under them as the same frames as the playlist's (TileLayout),
// in the view picked. A tap plays a file or opens a folder; + adds it to the
// playlist; holding a row opens its menu (ItemActions: play next, cut, copy,
// paste, rename, hide, trash…), holding a video's picture previews its
// scenes. The Downloads tab saves links (DownloadsView, DownloadManager).
SlidingPanel {
    id: root

    required property ScenePreview preview
    // What a held file or folder offers (the item menu).
    required property FileActions fileActions
    // The Downloads tab's (Main.qml's: the item menu downloads too).
    required property DownloadManager downloads
    // The Conversions tab's (Main.qml's: the prompt and the item menu reduce
    // too).
    required property ReduceManager reducer
    // The page link playing and its name (PlayerSession), for the Downloads
    // tab.
    property url playingLink
    property string playingLinkName
    // What plays now, marked with the playing bars.
    property url playingSource
    readonly property bool landscape: parent ? parent.width > parent.height : false
    // Room the header leaves on the right for the player's top corner
    // buttons (Main.qml), 136 dp where they show over the drawer.
    property real cornerRoom: 0
    // 0 the files, 1 the downloads, 2 the conversions.
    property int tab: 0
    property bool searchOpen: false
    // A tab tapped: shown; the one already on show, its list back to the
    // top, the header with it (the user's request, 2026-11-20).
    function reselect(tab: int): void {
        if (root.tab !== tab) {
            root.tab = tab
            return
        }
        if (tab === 0)
            list.toTop()
        else if (tab === 1)
            downloadsView.toTop()
        else
            reductionsView.toTop()
        headerHide.wake()
    }

    // What lies behind the drawer, for its glass's blur (Main.qml: Home
    // while it shows, else the video): never the drawer itself.
    property Item backdrop: null
    // How long the header waits after the last touch (the tests set more).
    property alias headerHideAfter: headerHide.hideAfter
    // The room the floating header takes at the list's top, as it comes
    // and goes.
    readonly property real headerRoom: headerBar.height * headerHide.shown
    // The playlist + adds to (MediaLists.addTarget): ✓ on what it holds
    // already, + on the rest, whatever another playlist holds (the user's
    // report of 2026-11-16: a file added to one playlist showed ✓ for a new
    // one).
    property PlaylistModel target: null
    // Folders whose files are still going in (URLs): a spinner.
    property list<string> adding
    // The settings panel's "Show hidden files" (FileBrowser keeps it).
    property alias showHidden: browser.showHidden

    // A file to play now.
    signal fileChosen(url file)
    // A file or a folder to add to the playlist.
    signal addChosen(url path)
    // A file to put in a playlist picked (PlaylistsDialog): the Downloads
    // tab's menu.
    signal addToPlaylistChosen(url file)
    // The link button: a link to open instead.
    signal urlRequested()

    // The home screen's "Browse storage": the files tab at the storage.
    function openStorage() {
        root.tab = 0
        browser.openPlace(0)
    }

    function add(url: url) {
        root.addChosen(url)
    }

    // Whether the playlist + adds to holds path (a file, or something in a
    // folder). Its count is read for the binding: a ✓ follows what comes in
    // and goes.
    function inTarget(path: url): bool {
        return root.target !== null && root.target.count >= 0 && root.target.holds(path)
    }

    // A folder's +: a spinner until PlayerSession says how many came in.
    function addFolder(url: url) {
        root.adding.push(url.toString())
        root.addChosen(url)
    }

    // PlayerSession.folderAdded: the spinner becomes ✓, and a toast says it
    // (README §9).
    function folderAdded(folder: url, folderName: string, count: int, playlist: string) {
        const key = folder.toString()
        const at = root.adding.indexOf(key)
        if (at >= 0)
            root.adding.splice(at, 1)
        toast.show(count === 1 ? qsTr("1 file from %1 added to “%2”").arg(folderName).arg(playlist)
                               : qsTr("%1 files from %2 added to “%3”").arg(count)
                                     .arg(folderName).arg(playlist))
    }

    // The playlist's "Add folder": the files tab on Movies, and how to go on.
    function pickFolderFor(playlist: string) {
        root.tab = 0
        for (let i = 0; i < browser.places.length; ++i) {
            if (browser.places[i].name === "Movies") {
                browser.openPlace(i)
                break
            }
        }
        toast.show(qsTr("Tap + on a folder to add it to “%1”").arg(playlist))
    }

    // The whole screen (the user's request of 2026-11-16; 90 % of it in
    // portrait until then). Its leading edge rounds only while it slides.
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    x: -width * slideOut
    visible: slideOut < 1
    radius: landscape || slideOut === 0 ? 0 : 16
    topLeftRadius: 0
    bottomLeftRadius: 0
    // Its surface is GlassSurface's (below).
    color: "transparent"

    // Back on screen: what changed meanwhile (a download saved, Termux's
    // files) shows.
    onOpenChanged: {
        if (open) {
            browser.refresh()
            headerHide.wake()
        }
    }

    // Closed: its pictures went with its rows (TileLayout.active); what Qt
    // and the heap still hold goes back too (the user's request).
    onVisibleChanged: {
        if (!visible)
            MemoryCare.release(root.Window.window)
    }

    // The folder on show opens where the user left it (FileBrowser.keepTop,
    // saved for each folder), once its listing holds that item: when the
    // list shows again (the drawer, the Files tab) and when the folder
    // changes (going back up included).
    property bool topPending: false

    function placeTop(): void {
        const row = browser.keptTop()
        if (row >= 0) {
            root.topPending = false
            list.showSourceRow(row)
        } else if (!browser.busy) {
            root.topPending = false  // Listed, and it isn't there (or none):
            list.positionViewAtBeginning()  // the top.
        }
    }

    // The folder's place, kept (FileBrowser.keepTop) only when a file is
    // opened from it, never as it scrolls (the user's choice of 2026-11-20,
    // as the playlist drawer's).
    function keepPlace(): void {
        const row = list.topSourceRow()
        if (row >= 0)
            browser.keepTop(row)
    }

    Connections {
        target: browser

        function onFolderChanged() {
            root.topPending = true
        }
    }

    Connections {
        target: layout

        function onActiveChanged() {
            if (layout.active)
                root.topPending = true
        }
        function onLaidOut() {
            if (root.topPending)
                root.placeTop()
        }
    }

    // Not while a finger moves it: then it follows the finger.
    Behavior on slideOut {
        enabled: !root.dragging

        NumberAnimation {
            duration: 250
            // Closing, it gathers speed as it leaves (easing-exit).
            easing.type: root.open ? Easing.OutCubic : Easing.InCubic
        }
    }

    // README §8: a shadow toward the player in portrait (none full screen).
    RectangularShadow {
        anchors.fill: root
        z: -1
        visible: !root.landscape
        offset.x: 10
        blur: 32
        radius: root.radius
        color: Qt.rgba(0, 0, 0, 0.6)
    }

    // Taps on the panel stay on it, away from the video below.
    MouseArea {
        anchors.fill: root
        preventStealing: true
    }

    FileBrowser {
        id: browser
    }

    // The menu a held row opens; "Show this folder alone" is the browser's.
    ItemActions {
        id: itemActions

        fileActions: root.fileActions
        onFolderAlone: folder => browser.openFolderUrl(folder)
    }

    // The folder on show follows a rename, goes up after a delete, and lists
    // what was pasted.
    Connections {
        target: root.fileActions

        function onMoved(from: url, to: url) {
            browser.pathMoved(from, to)
        }
        function onRemoved(url: url) {
            browser.pathRemoved(url)
        }
        function onPasted(folder: url) {
            browser.refresh()
        }
    }


    // The drawer as frosted glass over Home or the video (the Vulkanic
    // Ashes, 2026-11-20): what is behind, blurred (GlassSurface); the light
    // from the top-left lit at its top (gradient-panel); deeper toward the
    // bottom and toward the right, away from it; gradient-edge's glow along
    // its top. Over its shadow, under its content.
    GlassSurface {
        anchors.fill: root
        backdrop: root.backdrop
        tint: Config.drawerGlassColor
        opaqueColor: root.landscape ? Config.landscapeDrawerColor : Config.drawerColor
        shown: 1 - root.slideOut
    }

    Rectangle {
        width: root.width
        height: 160
        gradient: Gradient {
            GradientStop { position: 0; color: Config.panelTopColor }
            GradientStop { position: 1; color: Qt.rgba(29 / 255, 45 / 255, 70 / 255, 0) }
        }
    }

    Rectangle {
        anchors.bottom: root.bottom
        width: root.width
        height: root.height / 2
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(14 / 255, 14 / 255, 14 / 255, 0) }
            GradientStop { position: 1; color: Config.depthColor }
        }
    }

    EasedShade {
        anchors.fill: root
        from: 0
        to: 0.7
    }

    Rectangle {
        width: root.width
        height: 2
        gradient: Gradient {
            orientation: Gradient.Horizontal

            GradientStop { position: 0; color: Config.edgeStartColor }
            GradientStop { position: 1; color: Config.edgeEndColor }
        }
    }

    // The header goes a moment after the last touch (the user's request,
    // 2026-11-19) and comes back with a pull down at the list's top.
    IdleHide {
        id: headerHide

        held: root.searchOpen || !root.open || root.tab !== 0
    }

    // Any finger on the drawer, for headerHide: on top of everything, a
    // passive grab only, so the taps below get it as before (the panel's
    // MouseArea would take it first from a handler on the panel itself).
    Item {
        anchors.fill: parent
        z: 100

        PointHandler {
            target: null
            onActiveChanged: headerHide.touching = active
        }
    }

    ColumnLayout {
        id: column

        anchors.fill: root
        // The Files list runs under the header (headerRoom); the other tabs
        // start below it.
        anchors.topMargin: root.tab === 0 ? 0 : headerBar.height
        anchors.leftMargin: root.landscape ? 20 : 12
        anchors.rightMargin: root.landscape ? 20 : 12
        anchors.bottomMargin: root.landscape ? 0 : 12
        spacing: 6

        // Files.
        ColumnLayout {
            id: filesColumn

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tab === 0
            spacing: 6

            // Until the gallery's permissions are given (Android); Termux
            // needs none.
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: root.headerRoom
                visible: !browser.hasAccess
                spacing: 16

                Item {
                    Layout.fillHeight: true
                }

                Label {
                    Layout.fillWidth: true
                    text: qsTr("To show your videos, music and pictures, the app needs permission to read them.")
                    color: "white"
                    font.pixelSize: 16
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                }

                Button {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Allow access")
                    highlighted: true
                    onClicked: browser.requestAccess()
                }

                Item {
                    Layout.fillHeight: true
                }
            }

            TileView {
                id: list

                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: browser.hasAccess
                topMargin: root.headerRoom
                restoresScroll: false  // By item, for each folder: placeTop().
                // A pull down at the top brings the header back.
                onVerticalOvershootChanged: {
                    if (verticalOvershoot < -24)
                        headerHide.reveal()
                }
                // Where the list is as it scrolls: up brings the header back, down
                // lets it go again (IdleHide.follow, as Home's top line).
                onContentYChanged: headerHide.follow(contentY - originY)
                layout: TileLayout {
                    id: layout

                    model: browser
                    // Nothing laid out while hidden (the drawer closed, the
                    // other tab).
                    active: list.visible
                    width: list.width
                    rowHeight: root.landscape ? 130 : 200
                    gap: 4
                    feed: !root.landscape
                    feedMaxHeight: 375
                    indent: 20
                    settingsKey: "browser"
                }

                tileDelegate: MediaTile {
                    id: tile

                    required property int tileWidth
                    required property int tileHeight
                    required property bool showDuration
                    required property url url
                    required property string name
                    required property int kind
                    required property url thumbnail
                    required property real duration
                    required property real aspect
                    required property string ext

                    width: tileWidth
                    height: tileHeight
                    feed: layout.feed && layout.mode === TileLayout.Masonry
                    mediaSource: url
                    thumbnailUrl: thumbnail
                    shape: aspect
                    preview: root.preview
                    previewable: kind === ItemKind.Video
                    icon: Images.iconSource(kind === ItemKind.Audio ? "Music_Icon" : "Movie_Icon")
                    fileType: ext
                    durationText: duration > 0 && kind !== ItemKind.Image ? TimeText.clock(duration) : ""
                    roomForDuration: showDuration
                    label: name
                    current: url.toString() === root.playingSource.toString()
                    actionText: root.inTarget(url) ? "✓" : "+"
                    onTapped: {
                        root.keepPlace()
                        root.fileChosen(tile.url)
                    }
                    onActionClicked: root.add(tile.url)
                    onHeld: (x, y) => itemActions.openFor(tile.url, tile.name, -1, tile, x, y)
                }

                lineDelegate: MediaLine {
                    id: line

                    // Files only: folders are header rows in every view.
                    required property int tileWidth
                    required property url url
                    required property string name
                    required property int kind
                    required property url thumbnail
                    required property real duration
                    required property string ext

                    width: tileWidth
                    mediaSource: url
                    thumbnailUrl: thumbnail
                    preview: root.preview
                    previewable: kind === ItemKind.Video
                    icon: Images.iconSource(kind === ItemKind.Audio ? "Music_Icon" : "Movie_Icon")
                    fileType: ext
                    durationText: duration > 0 && kind !== ItemKind.Image ? TimeText.clock(duration) : ""
                    label: name
                    current: url.toString() === root.playingSource.toString()
                    actionText: root.inTarget(url) ? "✓" : "+"
                    onTapped: {
                        root.keepPlace()
                        root.fileChosen(line.url)
                    }
                    onActionClicked: root.add(line.url)
                    onHeld: (x, y) => itemActions.openFor(line.url, line.name, -1, line, x, y)
                }

                headerDelegate: FolderRow {
                    id: folder

                    required property int tileWidth
                    required property int sourceRow
                    required property url url
                    required property string name
                    required property bool expanded
                    required property string count

                    width: tileWidth
                    feed: layout.feed && layout.mode === TileLayout.Masonry
                    label: name
                    countText: count
                    opened: expanded
                    actionText: root.inTarget(url) ? "✓" : "+"
                    busy: root.adding.includes(url.toString())
                    onTapped: browser.toggle(folder.sourceRow)
                    onActionClicked: {
                        if (!folder.busy)
                            root.addFolder(folder.url)
                    }
                    onHeld: (x, y) => itemActions.openFor(folder.url, folder.name, -1, folder, x, y)
                }

                Label {
                    anchors.centerIn: parent
                    visible: list.count === 0 && !browser.busy
                    text: browser.search !== "" ? qsTr("Nothing matches") : qsTr("Nothing to play here")
                    color: Config.secondaryTextColor
                    font.pixelSize: 15
                }
            }
        }

        DownloadsView {
            id: downloadsView

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tab === 1
            downloads: root.downloads
            landscape: root.landscape
            mode: layout.mode
            playingLink: root.playingLink
            playingLinkName: root.playingLinkName
            onFileChosen: file => root.fileChosen(file)
            onAddChosen: file => root.addChosen(file)
            onAddToChosen: file => root.addToPlaylistChosen(file)
        }

        ReductionsView {
            id: reductionsView

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tab === 2
            reducer: root.reducer
            onFileChosen: file => root.fileChosen(file)
        }
    }

    // The header floats over the list as glass, its shadow under it (the
    // user's request, 2026-11-20: "o cabeçalho das gavetas fica em cima não
    // ocupando espaço com sombra", as Home's top line): the Files list runs
    // under it and keeps headerRoom free at its top. A moment after the last
    // touch it slides up and out, back with a pull at the list's top or a
    // scroll up (IdleHide); on the other tabs it stays.
    Item {
        id: headerBar

        width: root.width
        height: headerColumn.implicitHeight + 12
        y: -height * (1 - headerHide.shown)
        visible: headerHide.shown > 0

        GlassSurface {
            anchors.fill: parent
            backdrop: column
            tint: Config.drawerGlassColor
            opaqueColor: root.landscape ? Config.landscapeDrawerColor : Config.drawerColor
            shown: headerHide.shown
        }

        ColumnLayout {
            id: headerColumn

            x: column.x
            y: 6
            width: column.width
            spacing: 6
            opacity: headerHide.shown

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

                    // Never above the storage, which Android doesn't let apps read.
                    HeaderButton {
                        source: "icons/arrow-up.svg"
                        enabled: root.tab === 0 && browser.canGoUp
                        onClicked: browser.goUp()
                    }

                    HeaderButton {
                        source: "icons/folder_closed.svg"
                        tint: root.tab === 0 ? "white" : Config.secondaryTextColor
                        active: root.tab === 0
                        onClicked: root.reselect(0)
                    }

                    // With the number waiting or under way, while any are.
                    HeaderButton {
                        source: "icons/download.svg"
                        tint: root.tab === 1 ? "white" : Config.secondaryTextColor
                        active: root.tab === 1
                        onClicked: root.reselect(1)

                        CountBadge {
                            count: root.downloads.active
                        }
                    }

                    // The conversions to 1080p (Android only: MediaCodec).
                    HeaderButton {
                        visible: root.reducer.available
                        source: "icons/shrink.svg"
                        tint: root.tab === 2 ? "white" : Config.secondaryTextColor
                        active: root.tab === 2
                        onClicked: root.reselect(2)

                        CountBadge {
                            count: root.reducer.active
                        }
                    }

                    // A link to open (the URL popup).
                    HeaderButton {
                        source: "icons/link.svg"
                        onClicked: root.urlRequested()
                    }

                    HeaderButton {
                        visible: root.tab === 0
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

                    // The order of the files (FileBrowser::sortBy, kept for the
                    // next run); folders come first.
                    HeaderButton {
                        visible: root.tab === 0
                        source: ControlImages.iconSource("Sort_Icon")
                        onClicked: sortMenu.popup()

                        SmoothMenu {
                            id: sortMenu

                            MenuItem {
                                text: qsTr("Name, A to Z")
                                onTriggered: browser.sortBy(FileBrowser.ByName, true)
                            }
                            MenuItem {
                                text: qsTr("Name, Z to A")
                                onTriggered: browser.sortBy(FileBrowser.ByName, false)
                            }
                            MenuItem {
                                text: qsTr("Newest first")
                                onTriggered: browser.sortBy(FileBrowser.ByDate, false)
                            }
                            MenuItem {
                                text: qsTr("Oldest first")
                                onTriggered: browser.sortBy(FileBrowser.ByDate, true)
                            }
                            MenuItem {
                                text: qsTr("Largest first")
                                onTriggered: browser.sortBy(FileBrowser.BySize, false)
                            }
                            MenuItem {
                                text: qsTr("Smallest first")
                                onTriggered: browser.sortBy(FileBrowser.BySize, true)
                            }
                            MenuItem {
                                text: qsTr("Type, A to Z")
                                onTriggered: browser.sortBy(FileBrowser.ByType, true)
                            }
                            MenuItem {
                                text: qsTr("Type, Z to A")
                                onTriggered: browser.sortBy(FileBrowser.ByType, false)
                            }
                            // A random order, new at each tap.
                            MenuItem {
                                text: qsTr("Scramble")
                                onTriggered: browser.sortBy(FileBrowser.Scrambled, true)
                            }
                            MenuSeparator {}
                            // What "Hide" made disappear (names starting with a dot).
                            MenuItem {
                                text: qsTr("Show hidden files")
                                checkable: true
                                checked: browser.showHidden
                                onTriggered: browser.showHidden = checked
                            }
                        }
                    }

                    // Masonry, Double row, List: the downloads' too.
                    ViewButton {
                        layout: layout
                    }

                    // The whole folder on show goes to the playlist.
                    HeaderButton {
                        visible: root.tab === 0
                        enabled: browser.hasAccess
                        source: ControlImages.iconSource("Add_folder")
                        onClicked: root.addFolder(browser.folderUrl)
                    }

                    // What was cut or copied goes into the folder on show.
                    HeaderButton {
                        visible: root.tab === 0 && root.fileActions.canPaste
                                 && !root.fileActions.busy && browser.hasAccess
                        source: "icons/paste.svg"
                        ToolTip.visible: pressed
                        ToolTip.text: root.fileActions.clipboardText
                        onClicked: root.fileActions.paste(browser.folderUrl)
                    }

                    BusyIndicator {
                        visible: root.fileActions.busy || (root.tab === 0 && browser.busy)
                        running: visible
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                    }

                    // The downloads that are over leave the list (not their files).
                    HeaderButton {
                        visible: root.tab === 1 && root.downloads.hasFinished
                        source: ControlImages.iconSource("Trash_Icon")
                        onClicked: root.downloads.clearFinished()
                    }

                    // So do the conversions (not their copies).
                    HeaderButton {
                        visible: root.tab === 2 && root.reducer.hasFinished
                        source: ControlImages.iconSource("Trash_Icon")
                        onClicked: root.reducer.clearFinished()
                    }
                }
            }

            // The storage, its usual folders and Termux; then the folder on
            // show when it isn't one of them.
            ListView {
                id: places

                Layout.fillWidth: true
                Layout.preferredHeight: 30
                visible: root.tab === 0
                orientation: ListView.Horizontal
                spacing: 6
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: browser.places
                readonly property bool inPlace: browser.place >= 0
                    && browser.places[browser.place].url.toString() === browser.folderUrl.toString()

                delegate: AbstractButton {
                    id: placeButton

                    required property browserPlace modelData
                    required property int index

                    height: 30
                    leftPadding: 10
                    rightPadding: 10
                    contentItem: Label {
                        text: placeButton.modelData.name.toUpperCase()
                        color: "white"
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 4
                        color: browser.place === placeButton.index ? Config.activeColor
                                                                   : "transparent"
                    }
                    onClicked: browser.openPlace(placeButton.index)
                }

                footer: Item {
                    visible: !places.inPlace
                    width: visible ? folderChip.width + 6 : 0
                    height: 30

                    Rectangle {
                        id: folderChip

                        x: 6
                        width: folderLabel.implicitWidth + 20
                        height: 30
                        radius: 4
                        color: Config.activeColor

                        Label {
                            id: folderLabel

                            anchors.centerIn: parent
                            text: "› " + browser.folderName
                            color: "white"
                            font.pixelSize: 13
                            font.weight: Font.Medium
                        }
                    }
                }
            }

            // The files whose name holds the text; folders stay, to look
            // inside.
            SearchBox {
                id: searchField

                Layout.fillWidth: true
                visible: root.tab === 0 && root.searchOpen
                hint: qsTr("Search the files")
                onTextChanged: browser.search = text
            }
        }

        BarShadow {
            anchors.top: parent.bottom
            width: parent.width
            shown: headerHide.shown
        }
    }

    // The number waiting or under way on a tab's icon, while any are.
    // README §8–9: inside the panel, over the list.
    Toast {
        id: toast
    }

    component CountBadge: Rectangle {
        id: badge

        property int count: 0

        visible: count > 0
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 2
        width: 14
        height: 14
        radius: 7
        color: Config.highlightColor

        Label {
            anchors.centerIn: parent
            text: badge.count
            color: Config.mainColor
            font.pixelSize: 9
            font.bold: true
        }
    }
}
