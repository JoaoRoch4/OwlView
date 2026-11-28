// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Shapes
import io.qt.filenameprovider

// The light's glow on the ground (the Vulkanic Ashes' gradient-light,
// 2026-11-20): the app's one lamp (Lamp, at the top right since
// 2026-11-28) lights it, brightest in that corner and gone by the far
// side; on the dark ground only. Every value is C++'s (GroundGlow).
// Over the ground, under the content.
Shape {
    id: root

    readonly property GroundGlow lamp: GroundGlow {
        size: Qt.size(root.width, root.height)
    }

    visible: root.lamp.shows

    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeWidth: -1
        fillGradient: RadialGradient {
            centerX: root.lamp.center.x
            centerY: root.lamp.center.y
            centerRadius: root.lamp.glowRadius
            focalX: root.lamp.center.x
            focalY: root.lamp.center.y

            GradientStop {
                position: root.lamp.stops[0].position
                color: root.lamp.stops[0].color
            }
            GradientStop {
                position: root.lamp.stops[1].position
                color: root.lamp.stops[1].color
            }
            GradientStop {
                position: root.lamp.stops[2].position
                color: root.lamp.stops[2].color
            }
            GradientStop {
                position: root.lamp.stops[3].position
                color: root.lamp.stops[3].color
            }
        }
        startX: 0
        startY: 0

        PathLine { x: root.width; y: 0 }
        PathLine { x: root.width; y: root.height }
        PathLine { x: 0; y: root.height }
        PathLine { x: 0; y: 0 }
    }
}
