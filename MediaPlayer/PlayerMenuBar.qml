// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

Item {
    id: root

    implicitHeight: menuBar.height

    // "Open File": the app's file browser opens.
    signal openFileRequested()
    // "Open URL": the link popup opens.
    signal openUrlRequested()

    MenuBar {
        id: menuBar
        visible: !Config.isMobileTarget
        anchors.left: root.left
        leftPadding: 10
        topPadding: 10

        Material.foreground: Config.secondaryColor
        // Material's is dialogColor; the window shows through instead.
        background: Item {
            implicitHeight: 40
        }

        Menu {
            title: qsTr("&File")
            Material.background: Config.mainColor
            Material.foreground: Config.secondaryColor

            MenuItem {
                text: qsTr("Open &File")
                onTriggered: root.openFileRequested()
            }
            MenuItem {
                text: qsTr("Open &URL")
                onTriggered: root.openUrlRequested()
            }
        }
    }
}
