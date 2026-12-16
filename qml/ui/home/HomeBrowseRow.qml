// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// "Browse storage" (README §0): the last row of the home screen's folders,
// and what For you offers while it has nothing; the file browser opens at
// the storage.
AbstractButton {
    id: control

    implicitHeight: 64
    leftPadding: 16
    rightPadding: 16
    Accessible.name: qsTr("Browse storage")

    background: Rectangle {
        color: control.down ? Config.currentLineColor : "transparent"
    }

    contentItem: RowLayout {
        spacing: 16

        Item {
            Layout.preferredWidth: 36
            Layout.preferredHeight: 36

            Icon {
                anchors.centerIn: parent
                size: 26
                source: "../icons/search.svg"
                tint: Config.highlightColor
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: qsTr("Browse storage")
                color: NameText.color
                font: NameText.font
                elide: Text.ElideRight
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Every folder on the phone")
                color: CaptionText.color
                font: CaptionText.font
                elide: Text.ElideRight
            }
        }
    }
}
