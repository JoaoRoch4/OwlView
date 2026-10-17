// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import MediaControls
import Config
import io.qt.filenameprovider

// The playlist panel: translucent over the video, a drawer that slides in from
// the right edge. It only shows the C++ playlist (PlaylistModel, filtered by
// PlaylistSearch) and passes the user's taps on.
Rectangle {
    id: root

    required property PlaylistModel playlist
    required property ScenePreview preview
    // What a held entry offers (the item menu).
    required property FileActions fileActions
    // The loop mode's name; a tap on it asks the controls for the next mode.
    property string loopLabel
    property bool open: false
    // 0 shown, 1 out of the screen.
    // A pull from the screen's edge (EdgeDrag): how far the finger has it
    // out, 0 to 1, while it moves; -1 otherwise.
    property real dragOpen: -1
    property bool dragging: false
    property real slideOut: dragOpen >= 0 ? 1 - dragOpen : open ? 0 : 1
    readonly property bool landscape: parent ? parent.width > parent.height : false

    signal itemTapped(int index)
    // The "add" button: the file browser opens.
    signal addTapped()
    signal loopTapped()

    function clock(ms: real): string {
        const seconds = Math.floor(ms / 1000)
        const pad = (n) => (n < 10 ? "0" : "") + n
        const hours = Math.floor(seconds / 3600)
        const rest = pad(Math.floor(seconds / 60) % 60) + ":" + pad(seconds % 60)
        return hours > 0 ? hours + ":" + rest : rest
    }

    // A drawer from the right edge, as the file browser is from the left
    // (2026-10-16, the user's call; it was a bottom sheet in portrait).
    width: !parent ? 0 : landscape ? Math.max(340, parent.width * 0.5)
                                   : Math.round(parent.width * 0.9)
    height: parent ? parent.height : 0
    x: !parent ? 0 : parent.width - width * (1 - slideOut)
    visible: slideOut < 1
    radius: 16
    topRightRadius: 0
    bottomRightRadius: 0
    // Nearly opaque: a full-height drawer over the playback bar.
    color: Qt.rgba(0.07, 0.07, 0.09, 0.94)

    // Not while a finger moves it: then it follows the finger.
    Behavior on slideOut {
        enabled: !root.dragging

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

    // The menu a held entry opens.
    ItemActions {
        id: itemActions

        fileActions: root.fileActions
    }

    Popup {
        id: clearPopup

        anchors.centerIn: Overlay.overlay
        width: Math.min(320, (root.parent ? root.parent.width : 320) - 32)
        padding: 20
        modal: true

        background: Rectangle {
            color: Qt.rgba(0.07, 0.07, 0.09, 0.95)
            radius: 16
        }

        ColumnLayout {
            width: parent.width
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: qsTr("Clear the playlist?")
                color: "white"
                font.pixelSize: 18
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.alignment: Qt.AlignRight

                Button {
                    text: qsTr("Cancel")
                    flat: true
                    onClicked: clearPopup.close()
                }

                Button {
                    text: qsTr("Clear")
                    highlighted: true
                    onClicked: {
                        root.playlist.clear()
                        clearPopup.close()
                    }
                }
            }
        }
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
                Material.foreground: "white"
                onClicked: root.open = false
            }

            Item {
                Layout.fillWidth: true
            }

            ToolButton {
                text: root.loopLabel
                font.pixelSize: 15
                Material.foreground: "white"
                onClicked: root.loopTapped()
            }

            // Puts the list in order (PlaylistModel::sort).
            CustomButton {
                icon.source: ControlImages.iconSource("Sort_Icon")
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
                    MenuItem {
                        text: qsTr("Shuffle the order")
                        onTriggered: root.playlist.shuffleOrder()
                    }
                    MenuItem {
                        text: qsTr("Reverse the order")
                        onTriggered: root.playlist.reverse()
                    }
                }
            }

            // Empties the list, once confirmed.
            CustomButton {
                icon.source: ControlImages.iconSource("Trash_Icon")
                enabled: root.playlist.count > 0
                onClicked: clearPopup.open()
            }

            CustomButton {
                icon.source: ControlImages.iconSource("Add_file")
                onClicked: root.addTapped()
            }
        }

        // The title and the count, on a line of their own: the header's
        // buttons left them no room on a phone.
        Label {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            text: qsTr("Playlist (%1)").arg(root.playlist.count)
            color: "white"
            font.pixelSize: 20
            font.bold: true
            elide: Text.ElideRight
        }

        SearchField {
            id: searchField

            Layout.fillWidth: true
            placeholderText: qsTr("Search the playlist")
        }

        ListView {
            id: list

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            // The entries that match the search (C++), each with its place in
            // the playlist (playlistRow), which is what the taps pass on.
            model: PlaylistSearch {
                id: search

                playlist: root.playlist
                text: searchField.text
            }
            // A row being dragged by its handle keeps the list from scrolling.
            interactive: !reordering
            boundsBehavior: Flickable.DragAndOvershootBounds
            flickDeceleration: Config.flickDeceleration
            maximumFlickVelocity: Config.flickVelocity
            property bool reordering: false

            Component.onCompleted: positionViewAtIndex(root.playlist.currentIndex, ListView.Center)

            delegate: Rectangle {
                id: row

                required property int playlistRow
                required property url source
                required property string name
                required property bool isMovie
                required property url thumbnail
                required property real duration
                readonly property bool current: root.playlist.currentIndex === playlistRow
                property real dragDistance: 0

                width: list.width
                height: 72
                radius: 8
                color: current ? Qt.rgba(1, 1, 1, 0.14) : "transparent"
                z: handleDrag.active ? 2 : 0

                transform: Translate {
                    y: handleDrag.active ? row.dragDistance : 0
                }

                // Whether a press at (x, y) of the row fell on item.
                function pressedOn(item: Item, x: real, y: real): bool {
                    const point = item.mapFromItem(row, x, y)
                    return item.visible && item.contains(point)
                }

                TapHandler {
                    // A hold is not a tap: it opens the item menu, or on a
                    // video's thumbnail previews its scenes. Not on the drag
                    // handle or ✕.
                    longPressThreshold: 0.2
                    onTapped: root.itemTapped(row.playlistRow)
                    onLongPressed: {
                        const x = point.pressPosition.x
                        const y = point.pressPosition.y
                        if ((row.isMovie && row.pressedOn(thumbnail, x, y))
                                || row.pressedOn(dragHandle, x, y)
                                || row.pressedOn(removeButton, x, y)) {
                            return
                        }
                        itemActions.openFor(row.source, row.name, row.playlistRow, row, x, y)
                    }
                }

                RowLayout {
                    anchors.fill: row
                    anchors.leftMargin: 2
                    anchors.rightMargin: 2
                    spacing: 10

                    // Hold and move it to put the entry elsewhere (not while
                    // searching: the rows between are hidden).
                    Label {
                        id: dragHandle

                        enabled: search.text === ""
                        opacity: enabled ? 1 : 0.3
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
                                const to = Math.max(0, Math.min(root.playlist.count - 1, row.playlistRow + steps))
                                root.playlist.move(row.playlistRow, to)
                            }
                            onActiveTranslationChanged: {
                                if (active) {
                                    row.dragDistance = activeTranslation.y
                                }
                            }
                        }
                    }

                    // The thumbnail, with the duration; the current entry shows
                    // "playing" bars instead. Held, it previews the scenes.
                    SceneThumbnail {
                        id: thumbnail

                        Layout.preferredWidth: 112
                        Layout.preferredHeight: 63
                        source: row.source
                        thumbnail: row.thumbnail
                        preview: root.preview
                        icon: Images.iconSource(row.isMovie ? "Movie_Icon" : "Music_Icon")

                        Rectangle {
                            visible: !row.current && row.duration > 0 && !thumbnail.previewing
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
                            visible: row.current && !thumbnail.previewing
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
                        id: removeButton

                        text: "✕"
                        font.pixelSize: 18
                        Material.foreground: "white"
                        onClicked: root.playlist.remove(row.playlistRow)
                    }
                }
            }
        }
    }
}
