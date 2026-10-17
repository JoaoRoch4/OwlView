// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The file browser's Downloads tab: a link to save (or the one playing), in
// the quality picked, and the downloads with their progress, from
// DownloadManager (C++: yt-dlp, one at a time on a thread of its own). A tap
// on a saved one plays it, "+" adds it to the playlist, ✕ cancels one in
// progress or takes it off the list.
ColumnLayout {
    id: root

    required property DownloadManager downloads
    // The page link playing (PlayerSession.currentLink) and its name; empty
    // when what plays isn't one.
    property url playingLink
    property string playingLinkName
    // The last link given wasn't one.
    property bool notALink: false

    // A saved file to play now.
    signal fileChosen(url file)
    // A saved file to add to the playlist.
    signal addChosen(url file)

    function start() {
        root.notALink = !root.downloads.download(link.text)
        if (!root.notALink)
            link.clear()
    }

    spacing: 8

    TextField {
        id: link

        Layout.fillWidth: true
        placeholderText: qsTr("Link to save (YouTube…)")
        font.pixelSize: 15
        color: "white"
        placeholderTextColor: "#9a9a9a"
        inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
        Material.containerStyle: Material.Filled
        onAccepted: root.start()
        onTextChanged: root.notALink = false
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        Button {
            text: qsTr("Paste")
            flat: true
            Material.foreground: "white"
            onClicked: {
                link.clear()
                link.paste()
            }
        }

        Label {
            Layout.fillWidth: true
            text: root.notALink ? qsTr("That isn't a link.") : ""
            color: "#ff8a80"
            font.pixelSize: 13
            wrapMode: Text.Wrap
        }

        Button {
            text: qsTr("Download")
            highlighted: true
            enabled: link.text.trim() !== ""
            onClicked: root.start()
        }
    }

    // What plays, when it is a link.
    Button {
        id: playingButton

        Layout.fillWidth: true
        visible: root.playingLink.toString() !== ""
        flat: true
        text: qsTr("Download what's playing: %1").arg(root.playingLinkName)
        font.pixelSize: 14
        Material.foreground: "white"
        contentItem: Label {
            text: playingButton.text
            font: playingButton.font
            color: "white"
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
        }
        onClicked: root.downloads.download(root.playingLink.toString())
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8

        Label {
            text: qsTr("Quality")
            color: "#9a9a9a"
            font.pixelSize: 14
        }

        // In DownloadManager.Quality's order.
        ComboBox {
            Layout.fillWidth: true
            model: [qsTr("Up to 1080p"), qsTr("Up to 720p"), qsTr("Up to 480p"),
                    qsTr("Audio only")]
            currentIndex: root.downloads.quality
            onActivated: index => root.downloads.quality = index
        }
    }

    Label {
        Layout.fillWidth: true
        text: qsTr("Saved in %1, one at a time.").arg(root.downloads.folderName)
        color: "#9a9a9a"
        font.pixelSize: 13
        wrapMode: Text.Wrap
    }

    ListView {
        id: list

        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 4
        boundsBehavior: Flickable.DragAndOvershootBounds
        flickDeceleration: Config.flickDeceleration
        maximumFlickVelocity: Config.flickVelocity
        model: root.downloads

        Label {
            anchors.centerIn: parent
            visible: list.count === 0
            text: qsTr("Nothing downloaded yet")
            color: "#9a9a9a"
            font.pixelSize: 15
        }

        delegate: Item {
            id: entry

            required property int index
            required property string title
            required property int status
            required property real progress
            required property string detail
            required property url file
            readonly property bool waiting: status === DownloadManager.Queued
                                            || status === DownloadManager.Running

            width: list.width
            implicitHeight: content.implicitHeight + 12

            TapHandler {
                enabled: entry.status === DownloadManager.Done
                onTapped: root.fileChosen(entry.file)
            }

            RowLayout {
                id: content

                anchors.left: entry.left
                anchors.right: entry.right
                anchors.verticalCenter: entry.verticalCenter
                anchors.leftMargin: 4
                spacing: 6

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Label {
                        Layout.fillWidth: true
                        text: entry.title
                        color: "white"
                        font.pixelSize: 15
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    ProgressBar {
                        Layout.fillWidth: true
                        visible: entry.status === DownloadManager.Running
                        value: Math.max(0, entry.progress)
                        indeterminate: entry.progress < 0
                    }

                    Label {
                        Layout.fillWidth: true
                        text: entry.detail
                        color: entry.status === DownloadManager.Failed ? "#ff8a80" : "#9a9a9a"
                        font.pixelSize: 13
                        wrapMode: Text.Wrap
                        maximumLineCount: 3
                        elide: Text.ElideRight
                    }
                }

                ToolButton {
                    visible: entry.status === DownloadManager.Done
                    text: "+"
                    font.pixelSize: 22
                    Material.foreground: "white"
                    onClicked: root.addChosen(entry.file)
                }

                ToolButton {
                    text: "✕"
                    font.pixelSize: 16
                    Material.foreground: "white"
                    onClicked: {
                        if (entry.waiting)
                            root.downloads.cancel(entry.index)
                        else
                            root.downloads.remove(entry.index)
                    }
                }
            }
        }
    }
}
