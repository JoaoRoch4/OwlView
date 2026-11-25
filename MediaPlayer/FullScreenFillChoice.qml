// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// Settings → Playback: how a video in full screen fills the screen (the
// user's request, 2026-11-25), Preferences::fullScreenFill in its order.
ColumnLayout {
    id: root

    property bool open: false

    spacing: 0

    SettingsChoice {
        objectName: "fullScreenFillChoice"
        Layout.fillWidth: true
        label: qsTr("Video in full screen")
        subtitle: qsTr("Cropping never shows bars; the whole video always shows all of it.")
        options: [
            qsTr("The whole video, never cropped"),
            qsTr("Fill when its shape is close (crops up to 12 %)"),
            qsTr("Always fill the screen (crops what doesn't fit)")
        ]
        current: Preferences.fullScreenFill
        open: root.open
        onToggled: root.open = !root.open
        onPicked: (index) => {
            Preferences.fullScreenFill = index
            root.open = false
        }
    }
}
