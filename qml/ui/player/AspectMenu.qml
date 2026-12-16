// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The paused video's aspect submenu (the user's request of 2026-11-28): the
// item menu's "Aspect ratio" row opens it where the menu was (ItemActions).
// Its rows are VideoAspect's choices (C++), the current one checked; a tap
// sets the mode, which the stage follows (VideoStage). A back row returns to
// the item menu.
SmoothMenu {
    id: root

    required property VideoAspect aspect
    property list<aspectChoice> choices
    // The paused video's menu's kind, and its rows' sizes.
    readonly property DrawVideoMenu look: DrawVideoMenu {}

    // The back row: the item menu again, where this one was.
    signal backRequested()

    // Opens it at (x, y) of item, with the choices' names as they are now
    // (the language may have changed).
    function openAt(item: Item, x: real, y: real) {
        root.choices = root.aspect.choices()
        root.popup(item, x, y)
    }

    objectName: "aspectMenu"
    draw: root.look
    width: root.look.menuWidth
    margins: root.look.margins
    topPadding: root.look.padding
    bottomPadding: root.look.padding
    // Back closes it before it reaches the player (BackScope).
    focus: true
    Material.foreground: Config.secondaryColor

    // "‹ Aspect ratio": back to the item menu.
    MenuItem {
        id: back

        objectName: "aspectBack"
        implicitHeight: root.look.rowHeight
        leftPadding: 0
        rightPadding: root.look.sidePadding
        text: qsTr("Aspect ratio")
        onTriggered: root.backRequested()

        background: Rectangle {
            color: back.down ? Config.pressedColor
                 : back.hovered ? Config.currentLineColor : "transparent"
        }

        contentItem: Row {
            Item {
                width: root.look.iconColumn
                height: back.availableHeight

                Icon {
                    anchors.centerIn: parent
                    size: root.look.iconSize
                    rotation: 90
                    source: "../icons/chevron-down.svg"
                }
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: back.text
                color: Config.secondaryTextColor
                font.pixelSize: root.look.textSize
                font.bold: true
            }
        }
    }

    Rectangle {
        width: root.availableWidth
        height: 1
        color: Config.pressedColor
    }

    Repeater {
        model: root.choices

        MenuItem {
            id: row

            required property aspectChoice modelData
            required property int index

            readonly property bool current: row.modelData.mode === root.aspect.mode

            objectName: "aspectChoice-" + row.index
            implicitHeight: root.look.rowHeight
            leftPadding: 0
            rightPadding: root.look.sidePadding
            text: row.modelData.text
            onTriggered: root.aspect.mode = row.modelData.mode

            background: Rectangle {
                color: row.down ? Config.pressedColor
                     : row.hovered ? Config.currentLineColor : "transparent"
            }

            contentItem: Row {
                // The current one's check in the icon column.
                Item {
                    width: root.look.iconColumn
                    height: row.availableHeight

                    Icon {
                        objectName: "aspectCheck"
                        anchors.centerIn: parent
                        visible: row.current
                        size: root.look.iconSize
                        source: "../icons/check.svg"
                    }
                }

                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.text
                    color: Config.secondaryColor
                    font.pixelSize: root.look.textSize
                    font.bold: row.current
                }
            }
        }
    }
}
