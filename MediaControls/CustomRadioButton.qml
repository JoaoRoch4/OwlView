// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

// Only in the settings panel, which is dark in either theme: white.
RadioButton {
    id: control

    height: 20
    padding: 6  // Fusion's; Material's is 8, and 14 vertically.

    indicator: Rectangle {
        width: 20
        height: 20
        radius: 10
        x: control.leftPadding
        y: control.height / 2 - height / 2
        color: "transparent"
        border.color: "white"
        border.width: 2

        Rectangle {
            width: 10
            height: 10
            radius: 5
            color: Config.highlightColor
            anchors.centerIn: parent
            visible: control.checked
        }
    }

    contentItem: Label {
        text: control.text
        font.pixelSize: 18
        verticalAlignment: Text.AlignVCenter
        leftPadding: control.indicator.width + control.spacing
        color: "white"
    }
}
