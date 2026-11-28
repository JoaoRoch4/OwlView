// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The playlist drawer's tabs (the handoff of 2026-10-23, README §8): first
// History, Online and Device (the phone's videos), each with its icon
// (a clock, a globe, a phone; SVGs since 2026-11-24, emoji before), which never
// close; then a chip per playlist
// with its name, its count, the bars on the one that plays and a ✕ that
// closes it (none when only one is left); then + for a new one. They are
// MediaLists' Tabs: a tap goes to Tabs.tap() (another list shows; the one on
// show, reselected, goes back to the top); what plays is the player's to
// decide (C++).
// Holding a playlist's chip offers Rename and Delete (the user's request of
// 2026-11-16). The chips are named tab0, tab1… in that order, and the menu's
// items tabRename and tabDelete, for the screen tests.
ListView {
    id: root

    // Every list (C++): the tab on show, and the playlists (its library).
    required property MediaLists lists
    // The open tab's fill and ink come over (Animations).
    readonly property TabAnim anim: TabAnim {}
    readonly property PlaylistLibrary library: root.lists.library
    // The playlist whose chip was held (its row), for the menu.
    property int heldRow: -1
    // A tap on the tab already on show: its list goes back to the top
    // (the user's request, 2026-11-20).
    signal reselected()
    property string heldName

    Connections {
        target: root.lists

        function onReselected(key: string): void {
            root.reselected()
        }
    }

    // A chip of a list that is always there (the history, the online list).
    // An inline component sees none of this file's ids: lists comes in.
    component FixedChip: AbstractButton {
        id: chip

        required property MediaLists lists
        required property string tab
        required property string label
        // Its icon before the label (icons/<name>.svg).
        required property string iconName
        readonly property bool shown: chip.lists.current === chip.tab
        // The open chip's fill and ink come over (Animations).
        readonly property TabAnim anim: TabAnim {}

        height: 30
        leftPadding: 10
        rightPadding: 10
        Accessible.name: chip.label
        onClicked: chip.lists.tap(chip.tab)

        background: Rectangle {
            radius: 4
            color: chip.down ? Config.currentLineColor
                 : chip.shown ? Config.activeColor : "transparent"

            Behavior on color {
                ColorAnimation {
                    duration: chip.anim.durationFor(chip.shown)
                    easing: chip.anim.curveFor(chip.shown)
                }
            }
        }

        contentItem: Row {
            spacing: 6

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                source: "icons/" + chip.iconName + ".svg"
                size: 14
                tint: chip.shown ? Config.iconTint : Config.dimTextColor
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: chip.label
                color: chip.shown ? Config.secondaryColor : Config.dimTextColor
                font.pixelSize: 13

                Behavior on color {
                    ColorAnimation {
                        duration: chip.anim.durationFor(chip.shown)
                        easing: chip.anim.curveFor(chip.shown)
                    }
                }
                font.weight: Font.Medium
            }
        }
    }

    implicitHeight: 30
    orientation: ListView.Horizontal
    spacing: 6
    clip: true
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity
    model: root.library

    header: Row {
        height: 30
        spacing: root.spacing
        rightPadding: root.spacing

        FixedChip {
            objectName: "tab0"
            lists: root.lists
            tab: "history"
            iconName: "history"
            label: qsTr("History")
        }

        FixedChip {
            objectName: "tab1"
            lists: root.lists
            tab: "online"
            iconName: "globe"
            label: qsTr("Online")
        }

        FixedChip {
            objectName: "tab2"
            lists: root.lists
            tab: "device"
            iconName: "smartphone"
            label: qsTr("Device")
        }
    }

    delegate: AbstractButton {
        id: tab

        required property int index
        required property string name
        required property int count
        required property bool isPlaying
        readonly property bool shown: root.lists.current === String(tab.index)

        objectName: "tab" + (tab.index + 3)
        height: 30
        leftPadding: 10
        rightPadding: closeButton.visible ? 2 : 10
        Accessible.name: tab.name
        onClicked: root.lists.tap(String(tab.index))
        // A hold opens the playlist's menu, and is no tap.
        onPressAndHold: {
            root.heldRow = tab.index
            root.heldName = tab.name
            tabMenu.popup(tab, 0, tab.height)
        }

        background: Rectangle {
            radius: 4
            color: tab.down ? Config.currentLineColor
                 : tab.shown ? Config.activeColor : "transparent"

            Behavior on color {
                ColorAnimation {
                    duration: root.anim.durationFor(tab.shown)
                    easing: root.anim.curveFor(tab.shown)
                }
            }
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
                color: tab.shown ? Config.secondaryColor : Config.dimTextColor
                font.pixelSize: 13

                Behavior on color {
                    ColorAnimation {
                        duration: root.anim.durationFor(tab.shown)
                        easing: root.anim.curveFor(tab.shown)
                    }
                }
                font.weight: Font.Medium
                font.capitalization: Font.AllUppercase
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: tab.count
                color: Config.secondaryTextColor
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
                    color: closeButton.down ? Config.pressedColor : "transparent"
                }
                contentItem: Item {
                    Icon {
                        anchors.centerIn: parent
                        source: "icons/x.svg"
                        size: 14
                    }
                }
            }
        }
    }

    SmoothMenu {
        id: tabMenu

        // A held thing's menu (DrawContextMenu).
        draw: DrawItemMenu {}

        MenuItem {
            objectName: "tabRename"
            text: qsTr("Rename")
            onTriggered: renameDialog.open()
        }
        // As its ✕: not the last one.
        MenuItem {
            objectName: "tabDelete"
            text: qsTr("Delete playlist")
            enabled: root.library.count > 1
            onTriggered: root.library.close(root.heldRow)
        }
    }

    RenameDialog {
        id: renameDialog

        name: root.heldName
        onRenamed: (name) => root.library.rename(root.heldRow, name)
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
            onClicked: root.lists.showTab(String(root.library.create()))

            background: Rectangle {
                radius: 4
                color: newButton.down ? Config.currentLineColor : "transparent"
            }
            contentItem: Item {
                Icon {
                    anchors.centerIn: parent
                    source: "icons/plus.svg"
                    size: 18
                }
            }
        }
    }
}
