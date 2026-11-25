// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// Settings → Playback: how a video in full screen fills the screen (the
// user's request, 2026-11-25).
ColumnLayout {
    id: root

    spacing: 0

    SettingsChoice {
        objectName: "fullScreenFillChoice"
        Layout.fillWidth: true
        label: qsTr("Video in full screen")
    }
}
