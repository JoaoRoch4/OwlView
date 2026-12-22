// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Shapes
import Config
import io.qt.filenameprovider

// The playback rate: "1.0x ▾" in the bar; a tap opens the rates in a list
// above it. Both of the bar's layouts show the same rate (rateIndex) and
// report the pick.
AbstractButton {
    id: root

    readonly property list<real> rates: [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0, 2.5]
    property int rateIndex: 2
    // The list opens on the button's left edge (landscape), else centred.
    property bool listAtLeft: false
    readonly property bool listOpen: rateList.opened

    signal picked(int index)

    function label(rate: real): string {
        return rate.toFixed(rate * 10 % 1 ? 2 : 1) + "x"
    }

    implicitWidth: content.implicitWidth + 8
    implicitHeight: 40
    onClicked: rateList.open()

    contentItem: Item {
        Row {
            id: content

            anchors.centerIn: parent
            spacing: 4

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: root.label(root.rates[root.rateIndex])
                color: PictureText.color
                font: PictureText.font
            }

            // The ▾, drawn: Android's fonts have no glyph for it (a box).
            Shape {
                anchors.verticalCenter: parent.verticalCenter
                width: 8
                height: 5

                ShapePath {
                    strokeWidth: -1
                    fillColor: "white"
                    startX: 0
                    startY: 0

                    PathLine { x: 8; y: 0 }
                    PathLine { x: 4; y: 5 }
                    PathLine { x: 0; y: 0 }
                }
            }
        }
    }

    Popup {
        id: rateList

        // A modal as every other (DrawModal): nothing behind takes a touch.
        readonly property DrawMenu draw: DrawMenu {}
        // It lets go as it starts to close, not when it has faded: the tap after
        // a choice is for what is behind (DrawModal::letGo()).
        onAboutToShow: rateList.draw.open = true
        onAboutToHide: rateList.draw.letGo()
        modal: !rateList.visible || rateList.draw.open
        dim: false
        // Android's Back closes it, not what lies under it.
        focus: true
        x: root.listAtLeft ? 0 : (root.width - width) / 2
        y: -height - 4
        width: 96
        padding: 0
        topPadding: 8
        bottomPadding: 8

        background: Rectangle {
            color: Config.playerColor
            radius: 4
        }

        contentItem: Column {
            Repeater {
                model: root.rates

                Rectangle {
                    id: rateRow

                    required property int index
                    required property real modelData

                    width: 96
                    height: 40
                    color: index === root.rateIndex ? Qt.rgba(1, 1, 1, 0.12) : "transparent"

                    Label {
                        anchors.left: parent.left
                        anchors.leftMargin: 16
                        anchors.verticalCenter: parent.verticalCenter
                        text: root.label(rateRow.modelData)
                        color: PictureText.color
                        font: PictureText.font
                    }

                    TapHandler {
                        onTapped: {
                            root.picked(rateRow.index)
                            rateList.close()
                        }
                    }
                }
            }
        }
    }
}
