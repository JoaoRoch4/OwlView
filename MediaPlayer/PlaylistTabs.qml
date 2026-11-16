// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The playlist drawer's tabs (the handoff of 2026-10-23, README §8): a chip
// per playlist with its name, its count, the bars on the one that plays and
// a ✕ that closes it (none when only one is left), then + for a new one. A
// tap shows that playlist; what plays is the library's to decide (C++).
ListView {
    id: root

    required property PlaylistLibrary library

    implicitHeight: 30
    orientation: ListView.Horizontal
    spacing: 6
    clip: true
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity
    model: root.library

    delegate: AbstractButton {
        id: tab

        required property int index
        required property string name
        required property int count
        required property bool isPlaying
        readonly property bool shown: index === root.library.shownIndex

        objectName: "tab" + tab.index
        height: 30
        leftPadding: 10
        rightPadding: closeButton.visible ? 2 : 10
        Accessible.name: tab.name
        onClicked: root.library.show(tab.index)

        background: Rectangle {
            radius: 4
            color: tab.down ? Qt.rgba(1, 1, 1, 0.08)
                 : tab.shown ? Qt.rgba(1, 1, 1, 0.14) : "transparent"
        }

        contentItem: Row {
            spacing: 6

            EqualizerBars {
                anchors.verticalCenter: parent.verticalCenter
                visible: tab.isPlaying
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: tab.name
                color: tab.shown ? "white" : "#bbbbbb"
                font.pixelSize: 13
                font.weight: Font.Medium
                font.capitalization: Font.AllUppercase
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: tab.count
                color: "#9a9a9a"
                font.pixelSize: 12
            }

            AbstractButton {
                id: closeButton

                objectName: "tabClose"
                anchors.verticalCenter: parent.verticalCenter
                width: 26
                height: 26
                visible: root.library.count > 1
                Accessible.name: qsTr("Close this playlist")
                onClicked: root.library.close(tab.index)

                background: Rectangle {
                    radius: 13
                    color: closeButton.down ? Qt.rgba(1, 1, 1, 0.18) : "transparent"
                }
                contentItem: Label {
                    text: "✕"
                    color: "white"
                    font.pixelSize: 13
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    // A new "Playlist n", shown at once.
    footer: Item {
        width: newButton.width + root.spacing
        height: 30

        AbstractButton {
            id: newButton

            objectName: "tabNew"
            x: root.spacing
            width: 30
            height: 30
            Accessible.name: qsTr("New playlist")
            onClicked: root.library.show(root.library.create())

            background: Rectangle {
                radius: 4
                color: newButton.down ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
            }
            contentItem: Label {
                text: "+"
                color: "white"
                font.pixelSize: 20
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
    }
}
