// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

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
        color: NewBadgeText.color
        font: NewBadgeText.font
    }
}
