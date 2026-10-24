// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config

// A settings row with a switch (README §5): its label, an optional line under
// it, and the 36 × 20 switch, which slides in 0.15 s. A tap anywhere on the
// row flips it (the owner sets what on follows).
AbstractButton {
    id: control

    property string label
    property string subtitle
    property bool on: false

    signal flipped()

    implicitHeight: Math.max(48, texts.implicitHeight + 8)
    leftPadding: 4
    rightPadding: 4
    Accessible.role: Accessible.CheckBox
    Accessible.name: control.label
    Accessible.checked: control.on
    onClicked: control.flipped()

    background: Rectangle {
        radius: 6
        color: control.down ? Config.currentLineColor : "transparent"
    }

    contentItem: RowLayout {
        spacing: 12

        ColumnLayout {
            id: texts

            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: control.label
                color: "white"
                font.pixelSize: 15
                wrapMode: Text.Wrap
            }

            Label {
                Layout.fillWidth: true
                visible: control.subtitle !== ""
                text: control.subtitle
                color: Config.secondaryTextColor
                font.pixelSize: 12
                lineHeight: 1.35
                wrapMode: Text.Wrap
            }
        }

        Item {
            Layout.preferredWidth: 36
            Layout.preferredHeight: 20

            Rectangle {
                x: 2
                y: 3
                width: parent.width - 4
                height: 14
                radius: 7
                color: control.on ? Qt.rgba(158 / 255, 158 / 255, 158 / 255, 0.55)
                                  : Qt.rgba(1, 1, 1, 0.25)
            }

            Rectangle {
                x: control.on ? 16 : 0
                width: 20
                height: 20
                radius: 10
                color: control.on ? Config.highlightColor : "#e0e0e0"
                border.width: 1
                border.color: Qt.rgba(0, 0, 0, 0.25)

                Behavior on x {
                    NumberAnimation {
                        duration: 150
                    }
                }
            }
        }
    }
}
