// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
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
    // Which context menu it is (DrawContextMenu): a held item's, or the
    // paused video's (UiMain's playingActions). Its rows' sizes too.
    property DrawContextMenu draw: DrawItemMenu {}
    // The paused video's aspect (VideoStage's VideoAspect): its menu then
    // has an "Aspect ratio" row, which opens AspectMenu; null elsewhere.
    property VideoAspect aspect: null
    // The paused video's too: a "Statistics" row, checked while they show.
    property bool statsOffered: false
    property bool statsOn: false

    signal statsTapped()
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
    // visible, not opened: opened is false during a popup's enter and exit
    // transitions, so between the submenu going and the menu coming back
    // busy dropped for a moment (tst_ui_aspectmenu, 2026-11-28); the flags
    // cover the instant between one popup's closed and the next's popup().
    readonly property bool busy: menu.visible || aspectMenu.visible || root.aspectNext
                                 || root.menuNext || confirm.visible || rename.visible
                                 || info.visible
    // Where the menu opened, for its submenu and the way back from it.
    property Item openedOn: null
    property real openedX: 0
    property real openedY: 0
    // The next popup once the one on show has closed: the submenu after the
    // menu, the menu after the submenu's back row (two popups in one touch
    // fight over the transition and the focus).
    property bool aspectNext: false
    property bool menuNext: false

    // Opens the menu at (x, y) of item, for url (named name; playlistRow is
    // its row in the playlist, or -1 in the browser).
    function openFor(url: url, name: string, playlistRow: int, item: Item,
                     x: real, y: real) {
        root.url = url
        root.name = name
        root.playlistRow = playlistRow
        root.actions = root.fileActions.actionsFor(url, playlistRow, root.playlist)
        root.openedOn = item
        root.openedX = x
        root.openedY = y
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
            // Read off the GUI thread (InfoReader); shown at once, filled in.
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

    // A row of the paused video's own, over the item's actions.
    component VideoRow: MenuItem {
        id: videoRow

        property url picture
        // It opens a submenu: the chevron toward it.
        property bool submenu: false
        // What it switches is on: a check.
        property bool marked: false

        height: visible ? implicitHeight : 0
        implicitHeight: root.draw.rowHeight
        leftPadding: 0
        rightPadding: root.draw.sidePadding

        background: Rectangle {
            color: videoRow.down ? Config.pressedColor
                 : videoRow.hovered ? Config.currentLineColor : "transparent"
        }

        contentItem: Item {
            Item {
                id: videoIcon

                width: root.draw.iconColumn
                height: parent.height

                Icon {
                    anchors.centerIn: parent
                    size: root.draw.iconSize
                    source: videoRow.picture
                }
            }

            Label {
                anchors.left: videoIcon.right
                anchors.verticalCenter: parent.verticalCenter
                text: videoRow.text
                color: Config.secondaryColor
                font.pixelSize: root.draw.textSize
            }

            Icon {
                visible: videoRow.submenu || videoRow.marked
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                size: root.draw.iconSize
                rotation: videoRow.submenu ? -90 : 0
                source: videoRow.submenu ? "../icons/chevron-down.svg" : "../icons/check.svg"
            }
        }
    }

    // README §11 (DrawContextMenu's sizes): the item's name dimmed over a
    // divider, then the rows with their icon column.
    SmoothMenu {
        id: menu

        objectName: "itemMenu"
        draw: root.draw
        width: root.draw.menuWidth
        // Kept inside the window, wherever the finger was.
        margins: root.draw.margins
        topPadding: root.draw.padding
        bottomPadding: root.draw.padding
        Material.foreground: Config.secondaryColor

        // The submenu once this one has gone (aspectNext).
        onClosed: {
            if (!root.aspectNext)
                return
            // Opened before the flag goes, so busy never drops in between.
            aspectMenu.openAt(root.openedOn, root.openedX, root.openedY)
            root.aspectNext = false
        }

        // Which item it is.
        Label {
            width: menu.availableWidth
            height: root.draw.rowHeight
            leftPadding: root.draw.sidePadding
            rightPadding: root.draw.sidePadding
            verticalAlignment: Text.AlignVCenter
            text: FileNames.shown(root.name)
            color: Config.secondaryTextColor
            font.pixelSize: root.draw.textSize
            font.bold: true
            elide: Text.ElideMiddle
        }

        Rectangle {
            width: menu.availableWidth
            height: 1
            color: Config.pressedColor
        }

        // The paused video's: its aspect, in a submenu (AspectMenu).
        VideoRow {
            objectName: "aspectRow"
            visible: root.aspect !== null
            text: qsTr("Aspect ratio")
            picture: "../icons/aspect-ratio.svg"
            submenu: true
            onTriggered: root.aspectNext = true
        }

        // The live statistics over the video (StatsPanel), on or off.
        VideoRow {
            objectName: "statsRow"
            visible: root.statsOffered
            text: qsTr("Statistics")
            picture: "../icons/pulse.svg"
            marked: root.statsOn
            onTriggered: root.statsTapped()
        }

        Repeater {
            model: root.actions

            MenuItem {
                id: item

                required property fileAction modelData

                implicitHeight: root.draw.rowHeight
                leftPadding: 0
                rightPadding: root.draw.sidePadding
                topPadding: 0
                bottomPadding: 0
                text: modelData.text
                onTriggered: root.choose(modelData)

                background: Rectangle {
                    color: item.down ? Config.pressedColor
                         : item.hovered ? Config.currentLineColor : "transparent"
                }

                contentItem: Row {
                    leftPadding: item.modelData.icon !== "" ? 0 : root.draw.sidePadding

                    Item {
                        visible: item.modelData.icon !== ""
                        width: root.draw.iconColumn
                        height: item.availableHeight

                        Icon {
                            anchors.centerIn: parent
                            size: root.draw.iconSize
                            source: item.modelData.icon !== ""
                                    ? "../icons/" + item.modelData.icon + ".svg" : ""
                        }
                    }

                    Label {
                        objectName: "menuLabel"
                        anchors.verticalCenter: parent.verticalCenter
                        text: item.text
                        color: item.modelData.danger ? Config.errorColor : Config.secondaryColor
                        font.pixelSize: root.draw.textSize
                    }
                }
            }
        }
    }

    // The aspect's choices, where the menu was; its back row opens the menu
    // again. Only the paused video's menu has an aspect to choose.
    AspectMenu {
        id: aspectMenu

        aspect: root.aspect
        onBackRequested: root.menuNext = true
        onClosed: {
            if (!root.menuNext)
                return
            menu.popup(root.openedOn, root.openedX, root.openedY)
            root.menuNext = false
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

    // The one info window (InfoWindow, as every Info in the app) on the
    // item held.
    InfoWindow {
        id: info

        source: root.url
        onSearchFor: (text) => root.fileActions.tagSearchRequested(text)
    }
}
