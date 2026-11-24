// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import Config
import QtQuick.Controls.Material
import QtQuick.Layouts
import MediaControls
import io.qt.filenameprovider

// The player's error, for a while (ErrorNoticeAnim). At most the window's width less a margin, the
// text wrapped: FFmpeg's messages are long, and a phone is 360 dp wide.
Popup {
    id: errorPopup

    property alias errorMsg: label.text

    anchors.centerIn: Overlay.overlay
    width: Math.min(implicitWidth, (parent ? parent.width : implicitWidth) - 32)
    padding: 20
    // Android's Back closes it, not what lies under it.
    focus: true

    onOpened: closeTimer.restart()

    background: GlassSurface {
        draw: DrawDialog {}
        backdrop: ApplicationWindow.contentItem
    }

    ColumnLayout {
        width: parent.width
        spacing: 12

        Image {
            Layout.alignment: Qt.AlignHCenter
            source: ControlImages.plainIconSource("Error")
        }

        Label {
            id: label

            Layout.fillWidth: true
            color: Config.errorColor
            font.pixelSize: 18
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }
    }

    Timer {
        id: closeTimer

        readonly property ErrorNoticeAnim anim: ErrorNoticeAnim {}

        interval: closeTimer.anim.waitDuration
        onTriggered: errorPopup.close()
    }
}
