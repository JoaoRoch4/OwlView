// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import MediaControls
import Config

// The home screen's bottom bar (README §0): For you, Folders and Playlists,
// the tab on show white in a pill, the others grey. Its color reaches under
// the system's navigation bar (bottomInset) when the window does.
Rectangle {
    id: root

    property string tab
    property real bottomInset: 0

    signal chosen(string tab)

    implicitHeight: 64 + bottomInset
    color: "#1b1b1b"

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        color: Qt.rgba(1, 1, 1, 0.08)
    }

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 64
        spacing: 0

        NavButton {
            key: "foryou"
            label: qsTr("For you")
            glyph: Qt.resolvedUrl("icons/house.svg")
        }

        NavButton {
            key: "folders"
            label: qsTr("Folders")
            glyph: Qt.resolvedUrl("icons/folder_closed.svg")
        }

        NavButton {
            key: "playlists"
            label: qsTr("Playlists")
            glyph: ControlImages.iconSource("Playlist_Icon")
        }
    }

    // A tab: its icon in a pill (lit when on show) over its name.
    component NavButton: AbstractButton {
        id: button

        property string key
        property string label
        property url glyph
        readonly property bool selected: key === root.tab
        readonly property color tint: selected ? "white" : Config.secondaryTextColor

        Layout.fillWidth: true
        Layout.fillHeight: true
        Accessible.name: label
        onClicked: root.chosen(button.key)

        contentItem: Item {
            Column {
                anchors.centerIn: parent
                spacing: 4

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 56
                    height: 28
                    radius: 14
                    color: button.selected ? Config.activeColor : "transparent"

                    Icon {
                        anchors.centerIn: parent
                        size: 22
                        source: button.glyph
                        tint: button.tint
                    }
                }

                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: button.label
                    color: button.tint
                    font.pixelSize: 12
                    font.weight: Font.Medium
                }
            }
        }
    }
}
