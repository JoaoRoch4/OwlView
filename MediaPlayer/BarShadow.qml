// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Effects
import Config

// A bar's shadow on the list under it (the Vulkanic Ashes'
// gradient-bar-shadow masked by gradient-fade-down, 2026-11-20): a 14 dp
// strip deepening toward the right, away from the light, and fading
// downward. It leaves with its bar (shown, 0 gone), never left behind.
Item {
    id: root

    // The bar's own place: 1 shown, 0 gone.
    property real shown: 1

    implicitHeight: 14
    visible: shown > 0
    opacity: shown

    EasedShade {
        id: shade

        anchors.fill: parent
        visible: false
        layer.enabled: true
        from: 0.35
        to: 1
    }

    Rectangle {
        id: fade

        anchors.fill: parent
        visible: false
        layer.enabled: true
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 1) }
            GradientStop { position: 0.15; color: Qt.rgba(0, 0, 0, 0.82) }
            GradientStop { position: 0.32; color: Qt.rgba(0, 0, 0, 0.6) }
            GradientStop { position: 0.5; color: Qt.rgba(0, 0, 0, 0.38) }
            GradientStop { position: 0.68; color: Qt.rgba(0, 0, 0, 0.2) }
            GradientStop { position: 0.85; color: Qt.rgba(0, 0, 0, 0.07) }
            GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0) }
        }
    }

    // The mask's alpha, smoothly (threshold 0, spread 1).
    MultiEffect {
        objectName: "barShadowEffect"
        anchors.fill: parent
        source: shade
        maskEnabled: true
        maskSource: fade
        maskThresholdMin: 0
        maskSpreadAtMin: 1
    }
}
