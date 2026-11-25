// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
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
            // Read off the GUI thread (FileInfo); shown at once, filled in.
            fileInfo.durationMs = root.fileActions.durationOf(root.url)
            fileInfo.url = root.url
            fileInfo.refresh()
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

    // README §11: 280 dp, #424242, the item's name dimmed over a divider,
    // 48 dp rows with a 56 dp icon column.
    SmoothMenu {
        id: menu

        width: 280
        // Kept inside the window, wherever the finger was.
        margins: 8
        topPadding: 8
        bottomPadding: 8
        Material.foreground: Config.secondaryColor



        // Which item it is.
        Label {
            width: menu.availableWidth
            height: 48
            leftPadding: 16
            rightPadding: 16
            verticalAlignment: Text.AlignVCenter
            text: root.name
            color: Config.secondaryTextColor
            font.pixelSize: 16
            font.bold: true
            elide: Text.ElideMiddle
        }

        Rectangle {
            width: menu.availableWidth
            height: 1
            color: Config.pressedColor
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
                    color: item.down ? Config.pressedColor
                         : item.hovered ? Config.currentLineColor : "transparent"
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
                        objectName: "menuLabel"
                        anchors.verticalCenter: parent.verticalCenter
                        text: item.text
                        color: item.modelData.danger ? Config.errorColor : Config.secondaryColor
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

    // The file manager's info panel (Info's subclass, C++).
    FileInfo {
        id: fileInfo
    }

    // What FileInfo says about the item: its file section's rows.
    AppDialog {
        id: info

        readonly property list<infoRow> lines: fileInfo.sections.length > 0
                                               ? fileInfo.sections[0].rows : []

        ColumnLayout {
            width: parent.width
            spacing: 10

            Label {
                text: qsTr("Info")
                color: Config.secondaryColor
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
                        color: Config.secondaryTextColor
                        font.pixelSize: 12
                    }
                    Label {
                        Layout.fillWidth: true
                        text: infoLine.modelData.value
                        color: Config.secondaryColor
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
                    color: Config.secondaryTextColor
                    font.pixelSize: 14

                    Timer {
                        id: copiedTimer

                        // How long the note stays (FadeAnim: Animations).
                        readonly property FadeAnim anim: FadeAnim {}

                        interval: copiedTimer.anim.waitDuration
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
