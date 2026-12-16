// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The file browser's Downloads tab (the Claude Design handoff's 3a and 4d): a
// link to save (or the one playing), in the quality picked, and the downloads
// as the drawers' frames, in the files tab's view, from DownloadManager (C++:
// yt-dlp, one at a time on a thread of its own). Each shows its progress or
// its error; a tap on a saved one plays it, + adds it to the playlist, ↺
// tries one that failed or was cancelled again, ⏸ pauses one waiting or in
// progress and ▶ takes a paused one up from where it stopped (2026-11-18),
// ✕ cancels one waiting, in progress or paused, or takes it off the list;
// the header's Pause all / Resume all does it to every one. A hold opens
// its menu (the user's request of 2026-11-16): Try again, Pause, Resume,
// Cancel, Play, Add to a playlist…, Open post page (an image board's post),
// Fill in tags (an old download of one, 2026-11-25), Copy link, Remove from
// the list, each where it applies. Named for the screen tests: dl<row> (each
// entry), dlRetry/dlPause/dlResume/dlRemove (its buttons), dlPauseAll, and
// the menu's items menuRetry, menuPause, menuResume, menuCancel, menuPlay,
// menuAddTo, menuPost, menuFillTags, menuCopy, menuRemove.
ColumnLayout {
    id: root

    required property DownloadManager downloads
    property bool landscape: false
    // The drawer's margin at each side, which the masonry runs out over
    // (MediaDrawer.sideMargin).
    property real sideMargin: 0
    // The files tab's view (TileLayout.ViewMode).
    property int mode: TileLayout.Masonry
    // The page link playing (PlayerSession.currentLink) and its name; empty
    // when what plays isn't one.
    property url playingLink
    property string playingLinkName
    // The last link given wasn't one.
    property bool notALink: false
    // What + added this time (URLs): its + turns into ✓.
    property list<string> added

    // A saved file to play now.
    signal fileChosen(url file)
    // A saved file to add to the playlist.
    signal addChosen(url file)
    // A saved file to put in a playlist picked (PlaylistsDialog).
    signal addToChosen(url file)

    // The entry the menu is for: its row, status and file.
    property int menuRow: -1
    property int menuStatus: -1
    property url menuFile
    // Its post's page (empty without one), and whether its tags can be
    // filled in: asked of C++ when the menu opens.
    property string menuPost
    property bool menuFillable: false

    function openMenu(row: int, status: int, file: url, item: Item, x: real, y: real): void {
        root.menuRow = row
        root.menuStatus = status
        root.menuFile = file
        root.menuPost = root.downloads.postAt(row)
        root.menuFillable = root.downloads.canFillTags(row)
        Haptics.longPress()
        entryMenu.popup(item, x, y)
    }

    function retryable(status: int): bool {
        return status === DownloadManager.Failed || status === DownloadManager.Cancelled
    }

    function start() {
        root.notALink = !root.downloads.download(link.text)
        if (!root.notALink)
            link.clear()
    }

    function add(file: url) {
        root.addChosen(file)
        root.added.push(file.toString())
    }

    // Whether a tap at position (in from) falls on item, shown.
    function hits(item: Item, from: Item, position: point): bool {
        return item.visible && item.contains(item.mapFromItem(from, position.x, position.y))
    }

    // "Done · 48.2 MB" and the like come worded from C++ (detail).
    function waiting(status: int): bool {
        return status === DownloadManager.Queued || status === DownloadManager.Running
    }

    // Where the files go, and how many download at once.
    readonly property string folderWords: qsTr("Videos in %1, pictures in %2 · up to %3 at a time.")
        .arg(root.downloads.videoFolderName).arg(root.downloads.pictureFolderName)
        .arg(root.downloads.maxRunning)

    // Under way or paused: not over, so ✕ cancels it.
    function unfinished(status: int): bool {
        return root.waiting(status) || status === DownloadManager.Paused
    }

    spacing: 6

    SmoothMenu {
        id: entryMenu

        // A held thing's menu (DrawContextMenu).
        draw: DrawItemMenu {}

        MenuItem {
            objectName: "menuRetry"
            text: qsTr("Try again")
            visible: root.retryable(root.menuStatus)
            height: visible ? implicitHeight : 0
            onTriggered: root.downloads.retry(root.menuRow)
        }
        MenuItem {
            objectName: "menuPause"
            text: qsTr("Pause")
            visible: root.waiting(root.menuStatus)
            height: visible ? implicitHeight : 0
            onTriggered: root.downloads.pause(root.menuRow)
        }
        MenuItem {
            objectName: "menuResume"
            text: qsTr("Resume")
            visible: root.menuStatus === DownloadManager.Paused
            height: visible ? implicitHeight : 0
            onTriggered: root.downloads.resume(root.menuRow)
        }
        MenuItem {
            objectName: "menuCancel"
            text: qsTr("Cancel")
            visible: root.unfinished(root.menuStatus)
            height: visible ? implicitHeight : 0
            onTriggered: root.downloads.cancel(root.menuRow)
        }
        MenuItem {
            objectName: "menuPlay"
            text: qsTr("Play")
            visible: root.menuStatus === DownloadManager.Done
            height: visible ? implicitHeight : 0
            onTriggered: root.fileChosen(root.menuFile)
        }
        MenuItem {
            objectName: "menuAddTo"
            text: qsTr("Add to a playlist…")
            visible: root.menuStatus === DownloadManager.Done
            height: visible ? implicitHeight : 0
            onTriggered: root.addToChosen(root.menuFile)
        }
        MenuItem {
            objectName: "menuPost"
            text: qsTr("Open post page")
            visible: root.menuPost !== ""
            height: visible ? implicitHeight : 0
            onTriggered: root.downloads.openPost(root.menuRow)
        }
        MenuItem {
            objectName: "menuFillTags"
            text: qsTr("Fill in tags")
            visible: root.menuFillable
            height: visible ? implicitHeight : 0
            onTriggered: root.downloads.fillTags(root.menuRow)
        }
        MenuItem {
            objectName: "menuCopy"
            text: qsTr("Copy link")
            onTriggered: Clipboard.setText(root.downloads.linkAt(root.menuRow))
        }
        MenuItem {
            objectName: "menuRemove"
            text: qsTr("Remove from the list")
            visible: !root.waiting(root.menuStatus)
            height: visible ? implicitHeight : 0
            onTriggered: root.downloads.remove(root.menuRow)
        }
    }

    // The link, with paste inside it; the quality beside it in landscape;
    // then the download button.
    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        TextField {
            id: link

            Layout.fillWidth: true
            implicitHeight: 40
            topPadding: 0
            bottomPadding: 0
            leftPadding: 12
            rightPadding: 40
            verticalAlignment: TextInput.AlignVCenter
            placeholderText: qsTr("Link to save (YouTube…)")
            font: BodyText.font
            color: BodyText.color
            placeholderTextColor: Config.secondaryTextColor
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
            onAccepted: root.start()
            onTextChanged: root.notALink = false

            background: Rectangle {
                color: Config.fieldColor
                topLeftRadius: 4
                topRightRadius: 4

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: link.activeFocus ? 2 : 1
                    color: link.activeFocus ? Config.secondaryColor : Config.secondaryTextColor
                }
            }

            HeaderButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 36
                height: 40
                source: "../icons/paste.svg"
                onClicked: {
                    link.clear()
                    link.paste()
                }
            }
        }

        QualityBox {
            visible: root.landscape
            Layout.preferredWidth: 120
            manager: root.downloads
        }

        AbstractButton {
            Layout.preferredWidth: 40
            Layout.preferredHeight: 40
            opacity: link.text.trim() !== "" ? 1 : 0.45
            onClicked: root.start()

            contentItem: Item {
                Icon {
                    anchors.centerIn: parent
                    source: "../icons/download.svg"
                    tint: Config.mainColor
                }
            }
            background: Rectangle {
                radius: 4
                color: Config.highlightColor
            }
        }
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        visible: root.notALink
        text: qsTr("That isn't a link.")
        color: DetailText.errorColor
        font: DetailText.font
    }

    RowLayout {
        Layout.fillWidth: true
        visible: !root.landscape
        spacing: 8

        Label {
            Layout.leftMargin: 4
            text: qsTr("Quality")
            color: DetailText.color
            font: DetailText.font
        }

        QualityBox {
            Layout.fillWidth: true
            manager: root.downloads
        }
    }

    // What plays, when it is a link; where the files go beside it in
    // landscape.
    RowLayout {
        Layout.fillWidth: true
        spacing: 8

        AbstractButton {
            id: playingButton

            Layout.fillWidth: true
            Layout.preferredHeight: 30
            visible: root.playingLink.toString() !== ""
            leftPadding: 4
            rightPadding: 4
            onClicked: root.downloads.download(root.playingLink.toString())

            contentItem: RowLayout {
                spacing: 8

                Icon {
                    size: 18
                    source: "../icons/download.svg"
                }

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Download what's playing: %1").arg(root.playingLinkName)
                    color: SmallText.color
                    font: SmallText.font
                    elide: Text.ElideRight
                }
            }
            background: Rectangle {
                radius: 4
                color: playingButton.down ? Config.activeColor : "transparent"
            }
        }

        Label {
            visible: root.landscape || !playingButton.visible
            Layout.fillWidth: !playingButton.visible
            Layout.leftMargin: 4
            text: root.folderWords
            color: CaptionText.color
            font: CaptionText.font
        }
    }

    // Every one under way paused, or every paused one taken up.
    AbstractButton {
        id: pauseAll

        objectName: "dlPauseAll"
        Layout.alignment: Qt.AlignRight
        Layout.preferredHeight: 30
        visible: root.downloads.active > 0 || root.downloads.paused > 0
        leftPadding: 10
        rightPadding: 10
        text: root.downloads.active > 0 ? qsTr("Pause all") : qsTr("Resume all")
        onClicked: {
            if (root.downloads.active > 0)
                root.downloads.pauseAll()
            else
                root.downloads.resumeAll()
        }

        contentItem: Row {
            spacing: 6

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                source: root.downloads.active > 0 ? "../icons/pause.svg" : "../icons/play.svg"
                size: 14
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: pauseAll.text
                color: SmallText.color
                font: SmallText.font
            }
        }
        background: Rectangle {
            radius: 4
            color: pauseAll.down ? Config.activeColor : Config.fieldColor
        }
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        visible: !root.landscape && playingButton.visible
        text: root.folderWords
        color: CaptionText.color
        font: CaptionText.font
    }

    // Back to the top, smoothly (a tap on its tab, already on show).
    function toTop(): void {
        list.toTop()
    }

    TileView {
        id: list

        Layout.fillWidth: true
        Layout.fillHeight: true
        // The masonry from one edge of the screen to the other.
        Layout.leftMargin: list.masonry ? -root.sideMargin : 0
        Layout.rightMargin: list.masonry ? -root.sideMargin : 0
        layout: TileLayout {
            id: layout

            model: root.downloads
            // Nothing laid out while hidden (the drawer closed, the files
            // tab).
            active: list.visible
            width: list.width
            rowHeight: root.landscape ? 130 : 200
            gap: 4
            feed: !root.landscape
            feedMaxHeight: 375
            mode: root.mode
        }

        tileDelegate: Item {
            id: tile

            required property int tileWidth
            required property int tileHeight
            required property int sourceRow
            required property string title
            required property int status
            required property real progress
            required property string detail
            required property url file
            required property url thumbnail
            required property real aspect
            required property string ext
            readonly property bool feed: layout.feed && layout.mode === TileLayout.Masonry
            readonly property int barHeight: feed ? 50 : 40

            objectName: "dl" + tile.sourceRow
            width: tileWidth
            height: tileHeight
            clip: true
            opacity: status === DownloadManager.Queued || status === DownloadManager.Paused
                     ? 0.55 : 1

            Rectangle {
                anchors.fill: parent
                color: tile.feed && picture.status === Image.Ready ? "transparent"
                                                                   : Config.frameColor
            }

            // Asked for only while the tile is on screen.
            OnScreenImage {
                id: picture

                readonly property real shape: tile.aspect > 0 ? tile.aspect : 16 / 9
                // ThumbService's level for the frame (not this picture,
                // whose width follows it).
                readonly property int level: ThumbLevel.forPixels(
                    Math.max(tile.width, tile.height) * Screen.devicePixelRatio)

                width: tile.feed ? Math.min(tile.width, Math.round(tile.height * shape))
                                 : tile.width
                height: tile.height
                anchors.horizontalCenter: parent.horizontalCenter
                picture: tile.thumbnail
                sourceSize.width: level
                sourceSize.height: level
                fillMode: Image.PreserveAspectCrop
                visible: status === Image.Ready
            }

            Image {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: -tile.barHeight / 2
                visible: picture.status !== Image.Ready
                width: tile.feed ? 48 : 32
                height: width
                sourceSize.width: width
                sourceSize.height: height
                opacity: 0.5
                source: Images.iconSource(tile.ext === "m4a" ? "Music_Icon" : "Movie_Icon")
            }

            ExtBadge {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: 6
                anchors.rightMargin: tile.feed ? 10 : 8
                large: tile.feed
                text: tile.ext
            }

            Rectangle {
                id: bar

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: tile.barHeight
                color: Config.overlayColor

                // On the overlay, dark in both themes, everything reads the
                // palette's dark half (Colors.dark), the light theme's too.

                // The progress along its top while it runs.
                Rectangle {
                    visible: tile.status === DownloadManager.Running
                    width: parent.width
                    height: 3
                    color: Colors.dark(Colors.Ash500)

                    Rectangle {
                        width: parent.width * Math.max(0, tile.progress)
                        height: 3
                        color: Colors.dark(Colors.HighlightColor)
                    }
                }

                ColumnLayout {
                    anchors.left: parent.left
                    anchors.right: buttons.left
                    anchors.leftMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2

                    Label {
                        objectName: "dlTitle"
                        Layout.fillWidth: true
                        text: tile.title
                        color: PictureText.color
                        font: tile.feed ? PictureText.font : SmallPictureText.font
                        elide: Text.ElideRight
                    }

                    Label {
                        objectName: "dlDetail"
                        Layout.fillWidth: true
                        text: tile.detail
                        color: tile.status === DownloadManager.Failed
                               ? PictureCaptionText.errorColor
                               : PictureCaptionText.color
                        font: PictureCaptionText.font
                        elide: Text.ElideRight
                    }
                }

                Row {
                    id: buttons

                    anchors.right: parent.right
                    height: parent.height

                    Item {
                        id: addLabel

                        visible: tile.status === DownloadManager.Done
                        width: 40
                        height: parent.height

                        // On the bar, dark in both themes: white.
                        Icon {
                            anchors.centerIn: parent
                            source: root.added.includes(tile.file.toString())
                                    ? "../icons/check.svg" : "../icons/plus.svg"
                            size: 22
                            tint: "transparent"
                        }
                    }

                    // Tries one that failed or was cancelled again.
                    Item {
                        id: retryLabel

                        objectName: "dlRetry"
                        visible: root.retryable(tile.status)
                        width: 40
                        height: parent.height

                        // On the bar, dark in both themes: white.
                        Icon {
                            anchors.centerIn: parent
                            source: "../icons/rotate-ccw.svg"
                            size: 20
                            tint: "transparent"
                        }
                    }

                    // Pauses one waiting or in progress.
                    Item {
                        id: pauseLabel

                        objectName: "dlPause"
                        visible: root.waiting(tile.status)
                        width: 40
                        height: parent.height

                        // On the bar, dark in both themes: white.
                        Icon {
                            anchors.centerIn: parent
                            source: "../icons/pause.svg"
                            size: 18
                            tint: "transparent"
                        }
                    }

                    // Takes a paused one up from where it stopped.
                    Item {
                        id: resumeLabel

                        objectName: "dlResume"
                        visible: tile.status === DownloadManager.Paused
                        width: 40
                        height: parent.height

                        // On the bar, dark in both themes: white.
                        Icon {
                            anchors.centerIn: parent
                            source: "../icons/play.svg"
                            size: 18
                            tint: "transparent"
                        }
                    }

                    Item {
                        id: removeLabel

                        objectName: "dlRemove"
                        width: 40
                        height: parent.height

                        // On the bar, dark in both themes: white.
                        Icon {
                            anchors.centerIn: parent
                            source: "../icons/x.svg"
                            size: 18
                            tint: "transparent"
                        }
                    }
                }
            }

            TapHandler {
                longPressThreshold: Preferences.holdSeconds
                onLongPressed: root.openMenu(tile.sourceRow, tile.status, tile.file, tile,
                                             point.pressPosition.x, point.pressPosition.y)
                onTapped: (eventPoint) => {
                    const on = eventPoint.position
                    if (root.hits(retryLabel, tile, on)) {
                        root.downloads.retry(tile.sourceRow)
                    } else if (root.hits(pauseLabel, tile, on)) {
                        root.downloads.pause(tile.sourceRow)
                    } else if (root.hits(resumeLabel, tile, on)) {
                        root.downloads.resume(tile.sourceRow)
                    } else if (root.hits(removeLabel, tile, on)) {
                        if (root.unfinished(tile.status))
                            root.downloads.cancel(tile.sourceRow)
                        else
                            root.downloads.remove(tile.sourceRow)
                    } else if (root.hits(addLabel, tile, on)) {
                        root.add(tile.file)
                    } else if (tile.status === DownloadManager.Done) {
                        root.fileChosen(tile.file)
                    }
                }
            }
        }

        lineDelegate: MediaLine {
            id: line

            required property int tileWidth
            required property int sourceRow
            required property string title
            required property int status
            required property real progress
            required property string detail
            required property url file
            required property url thumbnail
            required property string ext

            objectName: "dl" + line.sourceRow
            width: tileWidth
            mediaSource: file
            thumbnailUrl: thumbnail
            icon: Images.iconSource(ext === "m4a" ? "Music_Icon" : "Movie_Icon")
            fileType: ext
            label: title
            detailText: detail
            detailColor: status === DownloadManager.Failed ? CaptionText.errorColor
                                                           : CaptionText.color
            progressValue: status === DownloadManager.Running ? Math.max(0, progress) : -1
            opacity: status === DownloadManager.Queued || status === DownloadManager.Paused
                     ? 0.55 : 1
            // One line has room for one button: again (failed, cancelled),
            // play (paused), pause (under way), else the x; the menu has the
            // rest.
            actionIcon: root.retryable(status) ? "rotate-ccw"
                        : status === DownloadManager.Paused ? "play"
                        : root.waiting(status) ? "pause" : "x"
            onTapped: {
                if (line.status === DownloadManager.Done)
                    root.fileChosen(line.file)
            }
            onActionClicked: {
                if (root.retryable(line.status))
                    root.downloads.retry(line.sourceRow)
                else if (line.status === DownloadManager.Paused)
                    root.downloads.resume(line.sourceRow)
                else if (root.waiting(line.status))
                    root.downloads.pause(line.sourceRow)
                else
                    root.downloads.remove(line.sourceRow)
            }
            onHeld: (x, y) => root.openMenu(line.sourceRow, line.status, line.file, line, x, y)
        }

        Label {
            anchors.centerIn: parent
            visible: list.count === 0
            text: qsTr("Nothing downloaded yet")
            color: HintText.color
            font: HintText.font
        }
    }

    // In DownloadManager.Quality's order. An inline component: it reaches
    // the downloads through its own property, not root.
    component QualityBox: ComboBox {
        id: box

        required property DownloadManager manager

        implicitHeight: 36
        model: [qsTr("1080p"), qsTr("720p"), qsTr("480p"), qsTr("Audio")]
        currentIndex: box.manager.quality
        font: BodyText.font
        onActivated: index => box.manager.quality = index

        background: Rectangle {
            color: Config.fieldColor
            topLeftRadius: 4
            topRightRadius: 4

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Config.secondaryTextColor
            }
        }
        indicator: Icon {
            x: box.width - width - 10
            y: (box.height - height) / 2
            size: 18
            source: "../icons/chevron-down.svg"
        }
    }
}
