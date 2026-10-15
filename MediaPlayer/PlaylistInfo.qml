// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Dialogs
import QtQuick.Layouts
import QtCore
import MediaControls
import Config
import io.qt.filenameprovider

// The playlist panel: translucent over the video, it slides up from the
// bottom in portrait and in from the right in landscape. It only shows the
// C++ playlist (PlaylistModel) and passes the user's taps on.
Rectangle {
    id: root

    required property PlaylistModel playlist
    // The loop mode's name; a tap on it asks the controls for the next mode.
    property string loopLabel
    property bool open: false
    // 0 shown, 1 out of the screen.
    property real slideOut: open ? 0 : 1
    readonly property bool landscape: parent ? parent.width > parent.height : false

    signal itemTapped(int index)
    signal filesChosen(list<url> files)
    signal folderChosen(url folder)
    signal loopTapped()

    function clock(ms: real): string {
        const seconds = Math.floor(ms / 1000)
        const pad = (n) => (n < 10 ? "0" : "") + n
        const hours = Math.floor(seconds / 3600)
        const rest = pad(Math.floor(seconds / 60) % 60) + ":" + pad(seconds % 60)
        return hours > 0 ? hours + ":" + rest : rest
    }

    width: !parent ? 0 : landscape ? Math.max(340, parent.width * 0.5) : parent.width
    height: !parent ? 0 : landscape ? parent.height : Math.round(parent.height * 0.55)
    x: !parent ? 0 : landscape ? parent.width - width * (1 - slideOut) : 0
    y: !parent ? 0 : landscape ? 0 : parent.height - height * (1 - slideOut)
    visible: slideOut < 1
    radius: 16
    color: Qt.rgba(0.07, 0.07, 0.09, 0.72)

    Behavior on slideOut {
        NumberAnimation {
            duration: 250
            easing.type: Easing.OutCubic
        }
    }

    // Taps on the panel stay on it, away from the video below.
    MouseArea {
        anchors.fill: root
        preventStealing: true
    }

    FileDialog {
        id: folderView
        title: qsTr("Add files to playlist")
        currentFolder: StandardPaths.standardLocations(StandardPaths.MoviesLocation)[0]
        fileMode: FileDialog.OpenFiles
        onAccepted: root.filesChosen(folderView.selectedFiles)
    }

    // Its videos and audio files go to the end of the list.
    FolderDialog {
        id: folderPicker
        title: qsTr("Add a folder to playlist")
        currentFolder: StandardPaths.standardLocations(StandardPaths.MoviesLocation)[0]
        onAccepted: root.folderChosen(folderPicker.selectedFolder)
    }

    ColumnLayout {
        anchors.fill: root
        anchors.margins: 12
        spacing: 8

        RowLayout {
            id: header

            Layout.fillWidth: true
            spacing: 6

            ToolButton {
                text: "←"
                font.pixelSize: 24
                palette.buttonText: "white"
                onClicked: root.open = false
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Playlist")
                color: "white"
                font.pixelSize: 20
                elide: Text.ElideRight
            }

            Label {
                text: "(%1)".arg(root.playlist.count)
                color: "#aaaaaa"
                font.pixelSize: 15
            }

            ToolButton {
                text: root.loopLabel
                font.pixelSize: 15
                palette.buttonText: "white"
                onClicked: root.loopTapped()
            }

            CustomButton {
                icon.source: ControlImages.iconSource("Add_folder")
                onClicked: folderPicker.open()
            }

            CustomButton {
                icon.source: ControlImages.iconSource("Add_file")
                onClicked: folderView.open()
            }
        }

        ListView {
            id: list

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: root.playlist
            // A row being dragged by its handle keeps the list from scrolling.
            interactive: !reordering
            property bool reordering: false

            Component.onCompleted: positionViewAtIndex(root.playlist.currentIndex, ListView.Center)

            delegate: Rectangle {
                id: row

                required property int index
                required property string name
                required property bool isMovie
                required property url thumbnail
                required property real duration
                readonly property bool current: root.playlist.currentIndex === index
                property real dragDistance: 0

                width: list.width
                height: 72
                radius: 8
                color: current ? Qt.rgba(1, 1, 1, 0.14) : "transparent"
                z: handleDrag.active ? 2 : 0

                transform: Translate {
                    y: handleDrag.active ? row.dragDistance : 0
                }

                TapHandler {
                    onTapped: root.itemTapped(row.index)
                }

                RowLayout {
                    anchors.fill: row
                    anchors.leftMargin: 2
                    anchors.rightMargin: 2
                    spacing: 10

                    // Hold and move it to put the entry elsewhere.
                    Label {
                        Layout.preferredWidth: 28
                        Layout.fillHeight: true
                        text: "≡"
                        color: "#cccccc"
                        font.pixelSize: 24
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter

                        DragHandler {
                            id: handleDrag

                            target: null
                            xAxis.enabled: false
                            onActiveChanged: {
                                list.reordering = active
                                if (active) {
                                    row.dragDistance = 0
                                    return
                                }
                                const steps = Math.round(row.dragDistance / (row.height + list.spacing))
                                const to = Math.max(0, Math.min(root.playlist.count - 1, row.index + steps))
                                root.playlist.move(row.index, to)
                            }
                            onActiveTranslationChanged: {
                                if (active) {
                                    row.dragDistance = activeTranslation.y
                                }
                            }
                        }
                    }

                    // The thumbnail, with the duration; the current entry shows
                    // "playing" bars instead.
                    Rectangle {
                        Layout.preferredWidth: 112
                        Layout.preferredHeight: 63
                        radius: 4
                        color: "#202024"
                        clip: true

                        Image {
                            anchors.fill: parent
                            source: row.thumbnail
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            visible: status === Image.Ready
                        }

                        Image {
                            anchors.centerIn: parent
                            visible: row.thumbnail.toString() === ""
                            source: Images.iconSource(row.isMovie ? "Movie_Icon" : "Music_Icon")
                        }

                        Rectangle {
                            visible: !row.current && row.duration > 0
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.margins: 4
                            width: durationLabel.implicitWidth + 8
                            height: durationLabel.implicitHeight + 2
                            radius: 3
                            color: Qt.rgba(0, 0, 0, 0.7)

                            Label {
                                id: durationLabel
                                anchors.centerIn: parent
                                text: "▶ " + root.clock(row.duration)
                                color: "white"
                                font.pixelSize: 11
                            }
                        }

                        Row {
                            visible: row.current
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.margins: 6
                            height: 14
                            spacing: 2

                            Repeater {
                                model: [8, 14, 10]

                                Rectangle {
                                    required property int modelData

                                    y: 14 - modelData
                                    width: 3
                                    height: modelData
                                    color: Config.highlightColor
                                }
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: row.name
                        color: row.current ? "white" : "#bbbbbb"
                        font.pixelSize: 15
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    ToolButton {
                        text: "✕"
                        font.pixelSize: 18
                        palette.buttonText: "white"
                        onClicked: root.playlist.remove(row.index)
                    }
                }
            }
        }
    }
}
