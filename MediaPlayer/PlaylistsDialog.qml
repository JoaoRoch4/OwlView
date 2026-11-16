// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// Every playlist, to show one or to put something in one (the user's
// requests of 2026-11-16): the drawer's 🗄 (beside "Add file") opens it to
// show a playlist; the item menu's "Add to playlist…" and the + of the
// history and the online list open it to pick where an entry goes, the
// playlists holding it already marked ✓ (each its own, as the file
// browser's). "New playlist" makes one and picks it. Main.qml acts on
// picked(). Named for the screen tests: playlist0…, newPlaylist.
AppDialog {
    id: root

    required property PlaylistLibrary library
    // What goes into the playlist picked; empty: it is only shown.
    property url adding
    readonly property bool addingSomething: root.adding.toString() !== ""

    // The playlist picked, by its row in the library.
    signal picked(int row)

    function showPlaylists(): void {
        root.adding = ""
        root.open()
    }

    function addTo(source: url): void {
        root.adding = source
        root.open()
    }

    // Whether the playlist at row holds what is being added.
    function holds(row: int): bool {
        const playlist = root.library.at(row)
        return playlist !== null && playlist.holds(root.adding)
    }

    function pick(row: int): void {
        root.close()
        root.picked(row)
    }

    ColumnLayout {
        width: parent.width
        spacing: 12

        Label {
            Layout.bottomMargin: 4
            text: root.addingSomething ? qsTr("Add to a playlist") : qsTr("Playlists")
            color: "white"
            font.pixelSize: 18
            font.bold: true
        }

        ListView {
            id: list

            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(list.contentHeight, 360)
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.library

            delegate: AbstractButton {
                id: entry

                required property int index
                required property string name
                required property int count
                required property bool isPlaying
                // The entry going in is there already.
                readonly property bool holding: root.addingSomething && root.holds(entry.index)

                objectName: "playlist" + entry.index
                width: list.width
                height: 48
                Accessible.name: entry.name
                onClicked: root.pick(entry.index)

                background: Rectangle {
                    radius: 8
                    color: entry.down ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
                }

                contentItem: RowLayout {
                    spacing: 10

                    EqualizerBars {
                        visible: entry.isPlaying
                    }

                    Label {
                        Layout.fillWidth: true
                        text: entry.name
                        color: "white"
                        font.pixelSize: 15
                        elide: Text.ElideRight
                    }

                    Label {
                        text: entry.count
                        color: Config.secondaryTextColor
                        font.pixelSize: 13
                    }

                    Label {
                        objectName: "holding"
                        visible: entry.holding
                        text: "✓"
                        color: "white"
                        font.pixelSize: 16
                    }
                }
            }
        }

        DialogButton {
            objectName: "newPlaylist"
            Layout.alignment: Qt.AlignRight
            kind: "primary"
            text: "+ " + qsTr("New playlist")
            onClicked: root.pick(root.library.create())
        }
    }
}
