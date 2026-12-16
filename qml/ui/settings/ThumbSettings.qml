// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Layouts
import io.qt.filenameprovider

// The settings' thumbnail rows (SettingsPanel, in Files): ThumbService's
// pages as compressed WebP or plain BMP (Preferences.compressThumbs, the
// user's choice of 2026-11-18), and Redo thumbnails, which has every one made
// again as it is next shown. tests/tst_ui_thumbsettings taps them by their
// objectNames.
ColumnLayout {
    id: root

    spacing: 2

    SettingsToggle {
        objectName: "compressThumbs"
        Layout.fillWidth: true
        label: qsTr("Compress thumbnails")
        subtitle: qsTr("Less space, slower to make. Off, they are made at once.")
        on: Preferences.compressThumbs
        onFlipped: Preferences.compressThumbs = !Preferences.compressThumbs
    }

    DialogButton {
        id: redoThumbs

        // Briefly after a tap, as the token's Copy.
        property bool done: false

        objectName: "redoThumbs"
        Layout.leftMargin: 4
        text: done ? qsTr("Thumbnails cleared") : qsTr("Redo thumbnails")
        kind: "primary"
        enabled: !done
        onClicked: {
            ThumbLevel.redoAll()
            redoThumbs.done = true
            redoneTimer.restart()
        }

        Timer {
            id: redoneTimer

            // How long the note stays (FadeAnim: Animations).
            readonly property FadeAnim anim: FadeAnim {}

            interval: redoneTimer.anim.waitDuration
            onTriggered: redoThumbs.done = false
        }
    }
}
