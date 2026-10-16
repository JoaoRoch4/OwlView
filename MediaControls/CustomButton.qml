// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects

Button {
    id: control
    flat: true
    // Fusion's sizes: Material's insets and padding would widen the playback bar.
    padding: 4
    topInset: 0
    bottomInset: 0
    leftInset: 0
    rightInset: 0
    // Sized by its icon, at least 32 for a finger: the background's blur adds
    // padding to its implicit size, which made every button wider.
    implicitWidth: Math.max(32, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(32, implicitContentHeight + topPadding + bottomPadding)

    // The icon at its size, centred when the layout makes the button wider.
    contentItem: Item {
        implicitWidth: image.implicitWidth
        implicitHeight: image.implicitHeight

        Image {
            id: image
            anchors.centerIn: parent
            source: control.icon.source
        }
    }

    background: MultiEffect {
        source: image
        anchors.fill: control
        visible: control.down
        opacity: 0.5
        shadowEnabled: true
        blurEnabled: true
        blur: 0.5
    }
}
