// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// The info panel (the playback bar's "i"): what plays and how (MediaInfo, in
// C++). The demo's Tracks and Theme tabs went on 2026-10-16 (the user's
// call). Dark and translucent like the playlist panel.
Rectangle {
    id: root
    implicitWidth: 380
    color: Qt.rgba(0.07, 0.07, 0.09, 0.72)
    radius: 16

    required property MediaInfo mediaInfo

    // The renderer's details exist only once the window has drawn.
    onVisibleChanged: {
        if (visible) {
            mediaInfo.refresh()
        }
    }

    MouseArea {
        anchors.fill: root
        preventStealing: true
    }

    Label {
        id: title
        x: 16
        height: 56
        verticalAlignment: Text.AlignVCenter
        text: qsTr("Info")
        color: "white"
        font.pixelSize: 18
    }

    MetadataInfo {
        width: root.width
        anchors.top: title.bottom
        anchors.bottom: root.bottom
        sections: root.mediaInfo.sections
    }
}
