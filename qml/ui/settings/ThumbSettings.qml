// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// The settings' thumbnail rows (SettingsPanel, in Files): Compress
// thumbnails, smaller pages (Preferences.compressThumbs); the thumbnail cache, every one the gallery lacks made now (ThumbCache), and Redo
// thumbnails, which has every one made again as it is next shown, and reads
// again all the app keeps of the files (TagScan.refile).
// tests/tst_ui_thumbsettings taps them by their objectNames.
ColumnLayout {
    id: root

    spacing: 2

    SettingsToggle {
        objectName: "compressThumbs"
        Layout.fillWidth: true
        label: qsTr("Compress thumbnails")
        subtitle: qsTr("A quarter to a third of the space, a little less sharp. For the ones made from now on; Redo thumbnails to change the rest.")
        on: Preferences.compressThumbs
        onFlipped: Preferences.compressThumbs = !Preferences.compressThumbs
    }

    DialogButton {
        objectName: "createThumbCache"
        Layout.leftMargin: 4
        text: qsTr("Create the thumbnail cache")
        kind: "primary"
        onClicked: ThumbCache.start()
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        text: qsTr("Makes every thumbnail the gallery lacks, now, with the whole processor. The app stops for it.")
        color: CaptionText.color
        font: CaptionText.font
        wrapMode: Text.Wrap
    }

    DialogButton {
        id: redoThumbs

        // Briefly after a tap, as the token's Copy.
        property bool done: false

        objectName: "redoThumbs"
        Layout.leftMargin: 4
        text: done ? qsTr("Redoing") : qsTr("Redo thumbnails")
        kind: "primary"
        enabled: !done
        onClicked: {
            ThumbLevel.redoAll()
            TagScan.refile()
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

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        text: qsTr("Also reads every file again: its length, size and tags, and the folders. Your playlists, positions and downloaded posts stay.")
        color: CaptionText.color
        font: CaptionText.font
        wrapMode: Text.Wrap
    }

    // Opens by itself, whoever started it.
    ThumbCacheDialog {
        objectName: "thumbCacheDialog"
    }
}
