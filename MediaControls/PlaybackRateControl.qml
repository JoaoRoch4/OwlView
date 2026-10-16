// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

// The playback rate, picked from a list (it was a slider from 0.5 to 2.5, too
// small to hit on a phone). Plain text and an arrow, no box: it sits in the
// playback bar's row.
ComboBox {
    id: root

    readonly property list<real> rates: [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0, 2.5]
    readonly property real playbackRate: rates[currentIndex]

    model: rates.map(rate => rate.toFixed(rate * 10 % 1 ? 2 : 1) + "x")
    currentIndex: 2
    flat: true
    font.pixelSize: 15
    leftPadding: 4
    rightPadding: arrow.width + 6
    topInset: 0
    bottomInset: 0
    // As wide as the longest rate, so the row doesn't move.
    implicitWidth: widest.advanceWidth + leftPadding + rightPadding
    implicitHeight: 40
    Material.foreground: Config.secondaryColor

    TextMetrics {
        id: widest
        font: root.font
        text: "0.75x"
    }

    background: Item {}

    contentItem: Label {
        text: root.displayText
        font: root.font
        color: Config.secondaryColor
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
    }

    indicator: Label {
        id: arrow

        x: root.width - width - 2
        y: (root.height - height) / 2
        text: "▾"
        font.pixelSize: 14
        color: Config.secondaryColor
    }
}
