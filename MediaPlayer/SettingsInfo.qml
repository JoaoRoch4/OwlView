// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import io.qt.filenameprovider

// The info card (the top corner's "i", README §6): what plays and how, or
// the picture on show (MediaInfo, in C++). The demo's Tracks and Theme tabs
// went on 2026-10-16 (the user's call). Dark and more translucent than the
// settings card, with its geometry.
Rectangle {
    id: root
    implicitWidth: 380
    color: Qt.rgba(18 / 255, 18 / 255, 23 / 255, 0.72)
    radius: 16

    required property MediaInfo mediaInfo

    // The renderer's details exist only once the window has drawn.
    onVisibleChanged: {
        if (visible) {
            mediaInfo.refresh()
        }
    }

    RectangularShadow {
        anchors.fill: root
        z: -1
        offset.y: 10
        blur: 30
        radius: root.radius
        color: Qt.rgba(0, 0, 0, 0.55)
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
