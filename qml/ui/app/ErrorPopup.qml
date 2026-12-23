// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import MediaControls
import io.qt.filenameprovider

// The player's error, for a while (ErrorNoticeAnim). At most the window's width less a margin, the
// text wrapped: FFmpeg's messages are long, and a phone is 360 dp wide.
AppDialog {
    id: errorPopup

    property alias errorMsg: label.text

    width: Math.min(implicitWidth, (parent ? parent.width : implicitWidth) - 32)

    onAboutToShow: UiSounds.play(UiSounds.Failed)
    onOpened: closeTimer.restart()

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
            color: TitleText.errorColor
            font: TitleText.font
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
