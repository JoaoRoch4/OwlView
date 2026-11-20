// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Shapes
import Config

// The light's glow on the ground (the Vulkanic Ashes' gradient-light,
// 2026-11-20): one source at the top-left lights the app, brightest in
// that corner and gone by the far side. Over the ground, under the content.
Shape {
    id: root

    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeWidth: -1
        fillGradient: RadialGradient {
            centerX: 0
            centerY: 0
            centerRadius: Math.max(root.width, root.height) * 1.1
            focalX: 0
            focalY: 0

            GradientStop { position: 0; color: Config.lightColor }
            GradientStop { position: 0.35; color: Qt.rgba(1, 1, 1, 0.025) }
            GradientStop { position: 0.6; color: Qt.rgba(1, 1, 1, 0.008) }
            GradientStop { position: 0.8; color: Qt.rgba(1, 1, 1, 0) }
        }
        startX: 0
        startY: 0

        PathLine { x: root.width; y: 0 }
        PathLine { x: root.width; y: root.height }
        PathLine { x: 0; y: root.height }
        PathLine { x: 0; y: 0 }
    }
}
