// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick

// The volume as a horizontal slider between the mute and volume icons, in the
// landscape bar. It shows volume and reports the user's moves, so it stays in
// step with the portrait bar's vertical one.
Row {
    id: root

    // From 0 to 1.
    property real volume: 1
    property real sliderWidth: 96

    signal volumeEdited(real volume)

    spacing: 4

    Image {
        anchors.verticalCenter: parent.verticalCenter
        width: 16
        height: 16
        sourceSize.width: 16
        sourceSize.height: 16
        source: ControlImages.darkIconSource("Mute_Icon")
    }

    CustomSlider {
        anchors.verticalCenter: parent.verticalCenter
        width: root.sliderWidth + leftPadding + rightPadding
        to: 100.0
        value: root.volume * 100
        onMoved: {
            root.volumeEdited(value / 100)
            // Dragging broke the binding: back to following the volume.
            value = Qt.binding(function (): real { return root.volume * 100 })
        }
    }

    Image {
        anchors.verticalCenter: parent.verticalCenter
        width: 20
        height: 20
        sourceSize.width: 20
        sourceSize.height: 20
        source: ControlImages.darkIconSource("Volume_Icon")
    }
}
