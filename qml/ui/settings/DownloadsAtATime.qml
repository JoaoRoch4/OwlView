// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// Settings → Downloads' row of how many download at once (the user,
// 2026-12-27: "coloca um combo de quantas threads pra download", "do lado do
// download e na página de configurações também"): 1 to 6, the Downloads
// tab's combo's number. Named for the screen tests: downloadsMaxRunning.
SettingsCombo {
    id: root

    required property DownloadManager downloads

    objectName: "downloadsMaxRunning"
    label: qsTr("Downloads at a time")
    options: ["1", "2", "3", "4", "5", "6"]
    current: root.downloads.maxRunning - 1
    onPicked: (index) => root.downloads.maxRunning = index + 1
}
