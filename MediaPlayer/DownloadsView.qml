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
// its error; a tap on a saved one plays it, + adds it to the playlist, ✕
// cancels one waiting or in progress, or takes it off the list.
ColumnLayout {
    id: root

    required property DownloadManager downloads
    property bool landscape: false
    // The files tab's view (TileLayout.ViewMode).
    property int mode: TileLayout.Large
    // The page link playing (PlayerSession.currentLink) and its name; empty
    // when what plays isn't one.
    property url playingLink
    property string playingLinkName
    // The last link given wasn't one.
    property bool notALink: false
    // What + added this time ({url: true}): its + turns into ✓.
    property var added: ({})

    // A saved file to play now.
    signal fileChosen(url file)
    // A saved file to add to the playlist.
    signal addChosen(url file)

    function start() {
        root.notALink = !root.downloads.download(link.text)
        if (!root.notALink)
            link.clear()
    }

    function add(file: url) {
        root.addChosen(file)
        const marks = Object.assign({}, root.added)
        marks[file.toString()] = true
        root.added = marks
    }

    // "Done · 48.2 MB" and the like come worded from C++ (detail).
    function waiting(status: int): bool {
        return status === DownloadManager.Queued || status === DownloadManager.Running
    }

    spacing: 6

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
            font.pixelSize: 15
            color: "white"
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
                    color: link.activeFocus ? "white" : Config.secondaryTextColor
                }
            }

            HeaderButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 36
                height: 40
                source: "icons/paste.svg"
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
                    source: "icons/download.svg"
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
        color: Config.errorColor
        font.pixelSize: 13
    }

    RowLayout {
        Layout.fillWidth: true
        visible: !root.landscape
        spacing: 8

        Label {
            Layout.leftMargin: 4
            text: qsTr("Quality")
            color: Config.secondaryTextColor
            font.pixelSize: 13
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
                    source: "icons/download.svg"
                }

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Download what's playing: %1").arg(root.playingLinkName)
                    color: "white"
                    font.pixelSize: 14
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
            text: qsTr("Saved in %1, one at a time.").arg(root.downloads.folderName)
            color: Config.secondaryTextColor
            font.pixelSize: 12
        }
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        visible: !root.landscape && playingButton.visible
        text: qsTr("Saved in %1, one at a time.").arg(root.downloads.folderName)
        color: Config.secondaryTextColor
        font.pixelSize: 12
    }

    TileView {
        id: list

        Layout.fillWidth: true
        Layout.fillHeight: true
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
            readonly property bool feed: layout.feed && layout.mode === TileLayout.Large
            readonly property bool compact: layout.mode === TileLayout.Small
            readonly property int barHeight: feed ? 50 : 40

            width: tileWidth
            height: tileHeight
            clip: true
            opacity: status === DownloadManager.Queued ? 0.55 : 1

            Rectangle {
                anchors.fill: parent
                color: tile.feed && picture.status === Image.Ready ? "transparent"
                                                                   : Config.frameColor
            }

            Image {
                id: picture

                readonly property real shape: tile.aspect > 0 ? tile.aspect : 16 / 9
                // ThumbService's level for the frame (not this picture,
                // whose width follows it).
                readonly property int level: {
                    const pixels = Math.max(tile.width, tile.height) * Screen.devicePixelRatio
                    return pixels <= 160 ? 160 : pixels <= 320 ? 320 : 640
                }

                width: tile.feed ? Math.min(tile.width, Math.round(tile.height * shape))
                                 : tile.width
                height: tile.height
                anchors.horizontalCenter: parent.horizontalCenter
                source: tile.thumbnail
                sourceSize.width: level
                sourceSize.height: level
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                visible: status === Image.Ready
            }

            Image {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: tile.compact ? 0 : -tile.barHeight / 2
                visible: picture.status !== Image.Ready
                width: tile.feed ? 48 : 32
                height: width
                sourceSize.width: width
                sourceSize.height: height
                opacity: 0.5
                source: Images.iconSource(tile.ext === "m4a" ? "Music_Icon" : "Movie_Icon")
            }

            ExtBadge {
                visible: !tile.compact
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: 6
                anchors.rightMargin: tile.feed ? 10 : 8
                large: tile.feed
                text: tile.ext
            }

            Rectangle {
                id: bar

                visible: !tile.compact
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: tile.barHeight
                color: Config.overlayColor

                // The progress along its top while it runs.
                Rectangle {
                    visible: tile.status === DownloadManager.Running
                    width: parent.width
                    height: 3
                    color: Qt.rgba(1, 1, 1, 0.2)

                    Rectangle {
                        width: parent.width * Math.max(0, tile.progress)
                        height: 3
                        color: Config.highlightColor
                    }
                }

                ColumnLayout {
                    anchors.left: parent.left
                    anchors.right: buttons.left
                    anchors.leftMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2

                    Label {
                        Layout.fillWidth: true
                        text: tile.title
                        color: "white"
                        font.pixelSize: tile.feed ? 15 : 13
                        elide: Text.ElideRight
                    }

                    Label {
                        Layout.fillWidth: true
                        text: tile.detail
                        color: tile.status === DownloadManager.Failed ? Config.errorColor
                                                                      : Config.dimTextColor
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }

                Row {
                    id: buttons

                    anchors.right: parent.right
                    height: parent.height

                    Label {
                        id: addLabel

                        visible: tile.status === DownloadManager.Done
                        width: 40
                        height: parent.height
                        text: root.added[tile.file.toString()] ? "✓" : "+"
                        color: "white"
                        font.pixelSize: 22
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    Label {
                        id: removeLabel

                        width: 40
                        height: parent.height
                        text: "✕"
                        color: "white"
                        font.pixelSize: 16
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            // Small: nothing but the picture.
            TapHandler {
                onTapped: (eventPoint) => {
                    const on = (item) => item.visible && !tile.compact
                        && item.contains(item.mapFromItem(tile, eventPoint.position.x,
                                                          eventPoint.position.y))
                    if (on(removeLabel)) {
                        if (root.waiting(tile.status))
                            root.downloads.cancel(tile.sourceRow)
                        else
                            root.downloads.remove(tile.sourceRow)
                    } else if (on(addLabel)) {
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

            width: tileWidth
            mediaSource: file
            thumbnailUrl: thumbnail
            icon: Images.iconSource(ext === "m4a" ? "Music_Icon" : "Movie_Icon")
            fileType: ext
            label: title
            detailText: detail
            detailColor: status === DownloadManager.Failed ? Config.errorColor
                                                           : Config.secondaryTextColor
            progressValue: status === DownloadManager.Running ? Math.max(0, progress) : -1
            opacity: status === DownloadManager.Queued ? 0.55 : 1
            actionText: "✕"
            onTapped: {
                if (line.status === DownloadManager.Done)
                    root.fileChosen(line.file)
            }
            onActionClicked: {
                if (root.waiting(line.status))
                    root.downloads.cancel(line.sourceRow)
                else
                    root.downloads.remove(line.sourceRow)
            }
        }

        Label {
            anchors.centerIn: parent
            visible: list.count === 0
            text: qsTr("Nothing downloaded yet")
            color: Config.secondaryTextColor
            font.pixelSize: 15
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
        font.pixelSize: 15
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
            source: "icons/chevron-down.svg"
        }
    }
}
