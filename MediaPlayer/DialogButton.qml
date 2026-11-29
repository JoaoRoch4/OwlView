// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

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
    font: ButtonText.font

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
                // As its label: the ground's colour on a filled button.
                tint: control.kind === "danger" || control.kind === "primary"
                      ? Config.mainColor : Config.iconTint
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                font: control.font
                // On a filled button the ground's colour (dark on the dark
                // theme's light fills, white on the light theme's darker
                // ones), else the ink.
                color: control.kind === "danger" || control.kind === "primary"
                       ? Config.mainColor : Config.secondaryColor
            }
        }
    }

    background: Rectangle {
        radius: 20
        color: control.kind === "danger" ? (control.down ? Qt.darker(Config.errorColor, 1.15)
                                                         : Config.errorColor)
             : control.kind === "primary" ? Config.highlightColor
             : control.down ? Config.pressedColor : "transparent"
    }
}
