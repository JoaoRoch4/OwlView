// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import Config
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
    property MediaList playlist: null
    property list<fileAction> actions
    // The menu or one of its dialogs is up (the player's controls stay).
    readonly property bool busy: menu.opened || confirm.opened || rename.opened || info.opened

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

    function choose(action: fileAction) {
        switch (action.ask) {
        case "confirm":
            confirm.action = action
            confirm.open()
            break
        case "name":
            rename.open()
            break
        case "info":
            // Read off the GUI thread; shown when it comes (onInfoReady).
            root.fileActions.requestInfo(root.url)
            break
        default:
            if (action.key === "alone")
                root.folderAlone(root.url)
            else
                root.fileActions.run(action.key, root.url, root.playlistRow, "",
                                     root.playlist)
        }
    }

    // README §11: 280 dp, #424242, the item's name dimmed over a divider,
    // 48 dp rows with a 56 dp icon column.
    SmoothMenu {
        id: menu

        width: 280
        // Kept inside the window, wherever the finger was.
        margins: 8
        topPadding: 8
        bottomPadding: 8
        Material.foreground: "white"

        background: Item {
            implicitWidth: 280

            // Its shadow falls away from the light, right and down.
            RectangularShadow {
                anchors.fill: parent
                offset.x: 6
                offset.y: 12
                blur: 32
                radius: 4
                color: Qt.rgba(0, 0, 0, 0.6)
            }

            // Frosted glass over the screen (the Vulkanic Ashes,
            // 2026-11-20): the window's content, blurred, not the overlay
            // the menu itself is in.
            GlassSurface {
                anchors.fill: parent
                radius: 4
                backdrop: ApplicationWindow.contentItem
                tint: Config.menuGlassColor
                opaqueColor: Config.menuColor
            }
        }

        // Which item it is.
        Label {
            width: menu.availableWidth
            height: 48
            leftPadding: 16
            rightPadding: 16
            verticalAlignment: Text.AlignVCenter
            text: root.name
            color: Qt.rgba(1, 1, 1, 0.38)
            font.pixelSize: 16
            font.bold: true
            elide: Text.ElideMiddle
        }

        Rectangle {
            width: menu.availableWidth
            height: 1
            color: Qt.rgba(1, 1, 1, 0.12)
        }

        Repeater {
            model: root.actions

            MenuItem {
                id: item

                required property fileAction modelData

                implicitHeight: 48
                leftPadding: 0
                rightPadding: 16
                topPadding: 0
                bottomPadding: 0
                text: modelData.text
                onTriggered: root.choose(modelData)

                background: Rectangle {
                    color: item.down ? Qt.rgba(1, 1, 1, 0.12)
                         : item.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
                }

                contentItem: Row {
                    leftPadding: item.modelData.icon !== "" ? 0 : 16

                    Item {
                        visible: item.modelData.icon !== ""
                        width: 56
                        height: item.availableHeight

                        Icon {
                            anchors.centerIn: parent
                            size: 24
                            source: item.modelData.icon !== ""
                                    ? "icons/" + item.modelData.icon + ".svg" : ""
                        }
                    }

                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: item.text
                        color: item.modelData.danger ? "#ff8a80" : "white"
                        font.pixelSize: 16
                    }
                }
            }
        }
    }

    // A yes/no before what can't be undone.
    ConfirmDialog {
        id: confirm

        property fileAction action

        question: confirm.action.question
        confirmText: confirm.action.text
        onConfirmed: root.fileActions.run(confirm.action.key, root.url, root.playlistRow, "",
                                          root.playlist)
    }

    // The new name, starting from the old one with its base selected.
    RenameDialog {
        id: rename

        name: root.fileActions.fileName(root.url)
        onRenamed: (name) => root.fileActions.run("rename", root.url, root.playlistRow, name,
                                                  root.playlist)
    }

    Connections {
        target: root.fileActions

        // Only for the item still asked about: the menu may have moved on.
        function onInfoReady(url: url, rows: list<infoRow>) {
            if (url.toString() !== root.url.toString())
                return
            info.lines = rows
            info.open()
        }
    }

    // What FileActions.requestInfo() says about the item.
    AppDialog {
        id: info

        property list<infoRow> lines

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

                    required property infoRow modelData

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

                DialogButton {
                    text: qsTr("Copy all")
                    iconSource: "icons/copy.svg"
                    onClicked: {
                        Clipboard.setLines(info.lines)
                        copied.show()
                    }
                }
                DialogButton {
                    text: qsTr("Close")
                    onClicked: info.close()
                }
            }
        }
    }
}
