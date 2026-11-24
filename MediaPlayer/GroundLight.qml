// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Shapes
import Config

// The light's glow on the ground (the Vulkanic Ashes' gradient-light,
// 2026-11-20): one source at the top-left lights the app, brightest in
// that corner and gone by the far side. Over the ground, under the content.
Shape {
    id: root

    // gradient-light: the ink (white) at alpha, on the dark ground only; on
    // the white one there is nothing lighter to show.
    function glow(alpha: real): color {
        return Qt.rgba(Config.secondaryColor.r, Config.secondaryColor.g,
                       Config.secondaryColor.b, alpha)
    }

    visible: Config.activeTheme === Config.Theme.Dark

    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeWidth: -1
        fillGradient: RadialGradient {
            centerX: 0
            centerY: 0
            centerRadius: Math.max(root.width, root.height) * 1.1
            focalX: 0
            focalY: 0

            GradientStop { position: 0; color: root.glow(0.05) }
            GradientStop { position: 0.35; color: root.glow(0.025) }
            GradientStop { position: 0.6; color: root.glow(0.008) }
            GradientStop { position: 0.8; color: root.glow(0) }
        }
        startX: 0
        startY: 0

        PathLine { x: root.width; y: 0 }
        PathLine { x: root.width; y: root.height }
        PathLine { x: 0; y: root.height }
        PathLine { x: 0; y: 0 }
    }
}
