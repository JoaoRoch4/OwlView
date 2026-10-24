// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// The menu a held item opens, in the file browser and in the playlist: what
// FileActions (C++) offers for it, worded there, then a confirmation, a new
// name or the item's info when the action asks for one, and the action run by
// FileActions. One per panel: openFor() with the item's URL, name and place.
// The popups belong here, not to the row, which a list may recycle or remove
// while they are open.
Item {
    id: root

    required property FileActions fileActions

    // "Show this folder alone": the browser's to do.
    signal folderAlone(url folder)

    // The item the menu is for, kept from openFor().
    property url url
    property string name
    property int playlistRow: -1
    // The playlist playlistRow is in (the drawer's); null for the one that
    // plays (the paused video's menu).
    property PlaylistModel playlist: null
    property var actions: []

    // Opens the menu at (x, y) of item, for url (named name; playlistRow is
    // its row in the playlist, or -1 in the browser).
    function openFor(url: url, name: string, playlistRow: int, item: Item,
                     x: real, y: real) {
        root.url = url
        root.name = name
        root.playlistRow = playlistRow
        root.actions = root.fileActions.actionsFor(url, playlistRow, root.playlist)
        Haptics.longPress()
        menu.popup(item, x, y)
    }

    function choose(action: var) {
        switch (action.ask) {
        case "confirm":
            confirm.action = action
            confirm.open()
            break
        case "name":
            rename.open()
            break
        case "info":
            info.lines = root.fileActions.info(root.url)
            info.open()
            break
        default:
            if (action.key === "alone")
                root.folderAlone(root.url)
            else
                root.fileActions.run(action.key, root.url, root.playlistRow, "",
                                     root.playlist)
        }
    }

    SmoothMenu {
        id: menu

        width: 280
        // Kept inside the window, wherever the finger was.
        margins: 8
        Material.foreground: "white"

        // Which item it is.
        MenuItem {
            enabled: false
            text: root.name
            font.bold: true
        }
        MenuSeparator {}

        Repeater {
            model: root.actions

            MenuItem {
                required property var modelData

                text: modelData.text
                icon.source: modelData.icon !== "" ? "icons/" + modelData.icon + ".svg" : ""
                icon.color: "white"
                Material.foreground: modelData.danger ? "#ff8a80" : "white"
                onTriggered: root.choose(modelData)
            }
        }
    }

    // A yes/no before what can't be undone.
    Popup {
        id: confirm

        property var action: ({})

        anchors.centerIn: Overlay.overlay
        width: Math.min(420, (Overlay.overlay ? Overlay.overlay.width : 420) - 32)
        padding: 20
        modal: true
        background: Rectangle {
            color: Qt.rgba(0.07, 0.07, 0.09, 0.97)
            radius: 16
        }

        ColumnLayout {
            width: parent.width
            spacing: 16

            Label {
                Layout.fillWidth: true
                text: confirm.action.question ?? ""
                color: "white"
                font.pixelSize: 16
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8

                Button {
                    text: qsTr("Cancel")
                    flat: true
                    Material.foreground: "white"
                    onClicked: confirm.close()
                }
                Button {
                    text: confirm.action.text ?? ""
                    highlighted: true
                    Material.accent: "#d32f2f"
                    onClicked: {
                        confirm.close()
                        root.fileActions.run(confirm.action.key, root.url,
                                             root.playlistRow, "", root.playlist)
                    }
                }
            }
        }
    }

    // The new name, starting from the old one with its base selected.
    Popup {
        id: rename

        anchors.centerIn: Overlay.overlay
        width: Math.min(420, (Overlay.overlay ? Overlay.overlay.width : 420) - 32)
        padding: 20
        modal: true
        background: Rectangle {
            color: Qt.rgba(0.07, 0.07, 0.09, 0.97)
            radius: 16
        }
        onOpened: {
            const name = root.fileActions.fileName(root.url)
            nameField.text = name
            const dot = name.lastIndexOf(".")
            nameField.select(0, dot > 0 ? dot : name.length)
            nameField.forceActiveFocus()
            Qt.inputMethod.show() // qmllint disable missing-property
        }

        function accept() {
            rename.close()
            root.fileActions.run("rename", root.url, root.playlistRow,
                                 nameField.text, root.playlist)
        }

        ColumnLayout {
            width: parent.width
            spacing: 16

            Label {
                text: qsTr("Rename")
                color: "white"
                font.pixelSize: 18
                font.bold: true
            }

            TextField {
                id: nameField

                Layout.fillWidth: true
                color: "white"
                inputMethodHints: Qt.ImhNoPredictiveText
                onAccepted: rename.accept()
            }

            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8

                Button {
                    text: qsTr("Cancel")
                    flat: true
                    Material.foreground: "white"
                    onClicked: rename.close()
                }
                Button {
                    text: qsTr("Rename")
                    highlighted: true
                    enabled: nameField.text.trim() !== ""
                    onClicked: rename.accept()
                }
            }
        }
    }

    // What FileActions.info() says about the item.
    Popup {
        id: info

        property var lines: []

        anchors.centerIn: Overlay.overlay
        width: Math.min(460, (Overlay.overlay ? Overlay.overlay.width : 460) - 32)
        padding: 20
        modal: true
        background: Rectangle {
            color: Qt.rgba(0.07, 0.07, 0.09, 0.97)
            radius: 16
        }

        ColumnLayout {
            width: parent.width
            spacing: 10

            Label {
                text: qsTr("Info")
                color: "white"
                font.pixelSize: 18
                font.bold: true
            }

            // A tap on a line copies its value.
            Repeater {
                model: info.lines

                ColumnLayout {
                    id: infoLine

                    required property var modelData

                    Layout.fillWidth: true
                    spacing: 2

                    TapHandler {
                        onTapped: {
                            Clipboard.setText(infoLine.modelData.value)
                            copied.show()
                        }
                    }

                    Label {
                        text: infoLine.modelData.label
                        color: "#9a9a9a"
                        font.pixelSize: 12
                    }
                    Label {
                        Layout.fillWidth: true
                        text: infoLine.modelData.value
                        color: "white"
                        font.pixelSize: 15
                        wrapMode: Text.WrapAnywhere
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                // "Copied", for a moment.
                Label {
                    id: copied

                    function show() {
                        copied.visible = true
                        copiedTimer.restart()
                    }

                    Layout.fillWidth: true
                    visible: false
                    text: qsTr("Copied")
                    color: "#9a9a9a"
                    font.pixelSize: 14

                    Timer {
                        id: copiedTimer

                        interval: 1500
                        onTriggered: copied.visible = false
                    }
                }
                Item {
                    Layout.fillWidth: !copied.visible
                }

                Button {
                    text: qsTr("Copy all")
                    flat: true
                    icon.source: "icons/copy.svg"
                    icon.color: "white"
                    Material.foreground: "white"
                    onClicked: {
                        Clipboard.setLines(info.lines)
                        copied.show()
                    }
                }
                Button {
                    text: qsTr("Close")
                    flat: true
                    Material.foreground: "white"
                    onClicked: info.close()
                }
            }
        }
    }
}
