// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

// A dialog's button (README §11–17): a 40 dp pill, 15 dp medium text.
// "text" is plain (Cancel, Close), "primary" filled grey (Open, Rename,
// Clear), "danger" filled red (Delete for good); disabled at 45 %.
AbstractButton {
    id: control

    property string kind: "text"
    property url iconSource

    implicitWidth: row.implicitWidth + leftPadding + rightPadding
    implicitHeight: 40
    leftPadding: kind === "text" ? (iconSource.toString() !== "" ? 12 : 16) : 24
    rightPadding: kind === "text" ? 16 : 24
    opacity: enabled ? 1 : 0.45
    font.pixelSize: 15
    font.weight: Font.Medium

    contentItem: Item {
        Row {
            id: row

            anchors.centerIn: parent
            spacing: 8

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.iconSource.toString() !== ""
                size: 18
                source: control.iconSource
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                font: control.font
                color: "white"
            }
        }
    }

    background: Rectangle {
        radius: 20
        color: control.kind === "danger" ? (control.down ? "#b71c1c" : "#d32f2f")
             : control.kind === "primary" ? Config.highlightColor
             : control.down ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
    }
}
