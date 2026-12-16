// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// A shade that deepens away from the lamp (the Vulkanic Ashes'
// gradient-depth, gradient-depth-panel and gradient-bar-shadow,
// 2026-11-20; Lamp since 2026-11-28, the light at the top right, so toward
// the left): shade from `from` opacity on the lamp's side to `to` on the
// other, eased (t², 9 stops) so no band shows. Every value is C++'s (Shade,
// Render::shadeStops).
Rectangle {
    id: root

    property real from: 0
    property real to: 0.45
    readonly property Shade shade: Shade {
        from: root.from
        to: root.to
    }

    gradient: Gradient {
        orientation: Gradient.Horizontal

        GradientStop {
            position: root.shade.stops[0].position
            color: root.shade.stops[0].color
        }
        GradientStop {
            position: root.shade.stops[1].position
            color: root.shade.stops[1].color
        }
        GradientStop {
            position: root.shade.stops[2].position
            color: root.shade.stops[2].color
        }
        GradientStop {
            position: root.shade.stops[3].position
            color: root.shade.stops[3].color
        }
        GradientStop {
            position: root.shade.stops[4].position
            color: root.shade.stops[4].color
        }
        GradientStop {
            position: root.shade.stops[5].position
            color: root.shade.stops[5].color
        }
        GradientStop {
            position: root.shade.stops[6].position
            color: root.shade.stops[6].color
        }
        GradientStop {
            position: root.shade.stops[7].position
            color: root.shade.stops[7].color
        }
        GradientStop {
            position: root.shade.stops[8].position
            color: root.shade.stops[8].color
        }
    }
}
