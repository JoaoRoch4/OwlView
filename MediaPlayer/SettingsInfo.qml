// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import Config
import QtQuick.Controls.Material
import io.qt.filenameprovider

// The info card (the top corner's "i", README §6): what plays and how, or
// the picture on show (MediaInfo, in C++). The demo's Tracks and Theme tabs
// went on 2026-10-16 (the user's call). A dialog's glass (DrawDialog), as
// the settings card.
Rectangle {
    id: root
    implicitWidth: 380
    color: "transparent"
    radius: 16

    required property MediaInfo mediaInfo
    // What lies behind the card, for its glass (UiMain: Home or the video).
    property Item backdrop: null

    // The renderer's details exist only once the window has drawn.
    onVisibleChanged: {
        if (visible) {
            mediaInfo.refresh()
        }
    }

    // A card as every dialog is (DrawDialog: its glass, shadow and light).
    GlassSurface {
        anchors.fill: root
        z: -1
        draw: DrawDialog {}
        backdrop: root.backdrop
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
        color: Config.secondaryColor
        font.pixelSize: 18
    }

    MetadataInfo {
        width: root.width
        anchors.top: title.bottom
        anchors.bottom: root.bottom
        sections: root.mediaInfo.sections
    }
}
