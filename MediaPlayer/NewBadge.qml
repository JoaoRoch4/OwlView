// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

// "NEW" on a home screen tile or folder (README §0).
Rectangle {
    implicitWidth: label.implicitWidth + 12
    implicitHeight: 18
    radius: 3
    color: Config.highlightColor

    Label {
        id: label

        anchors.centerIn: parent
        text: qsTr("NEW")
        color: Config.mainColor
        font.pixelSize: 10
        font.weight: Font.Bold
        font.letterSpacing: 0.4
    }
}
