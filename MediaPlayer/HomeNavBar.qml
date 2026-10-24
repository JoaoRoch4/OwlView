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

        Repeater {
            model: [
                {key: "foryou", label: qsTr("For you"), icon: Qt.resolvedUrl("icons/house.svg")},
                {key: "folders", label: qsTr("Folders"), icon: Qt.resolvedUrl("icons/folder_closed.svg")},
                {key: "playlists", label: qsTr("Playlists"), icon: ControlImages.iconSource("Playlist_Icon")}
            ]

            delegate: AbstractButton {
                id: button

                required property var modelData
                readonly property bool selected: modelData.key === root.tab
                readonly property color tint: selected ? "white" : Config.secondaryTextColor

                Layout.fillWidth: true
                Layout.fillHeight: true
                Accessible.name: modelData.label
                onClicked: root.chosen(modelData.key)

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
                                source: button.modelData.icon
                                tint: button.tint
                            }
                        }

                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: button.modelData.label
                            color: button.tint
                            font.pixelSize: 12
                            font.weight: Font.Medium
                        }
                    }
                }
            }
        }
    }
}
