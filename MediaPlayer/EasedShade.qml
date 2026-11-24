// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config

// A shade that deepens toward the right, away from the light (the Vulkanic
// Ashes' gradient-depth, gradient-depth-panel and gradient-bar-shadow,
// 2026-11-20): shade from `from` opacity at the left to `to` at the right,
// eased (t², 9 stops) so no band shows.
Rectangle {
    id: root

    property color shade: Config.shadowColor
    property real from: 0
    property real to: 0.45

    function at(t: real): color {
        return Qt.rgba(root.shade.r, root.shade.g, root.shade.b,
                       (root.from + (root.to - root.from) * t * t) * Config.shadowStrength)
    }

    gradient: Gradient {
        orientation: Gradient.Horizontal

        GradientStop { position: 0; color: root.at(0) }
        GradientStop { position: 0.125; color: root.at(0.125) }
        GradientStop { position: 0.25; color: root.at(0.25) }
        GradientStop { position: 0.375; color: root.at(0.375) }
        GradientStop { position: 0.5; color: root.at(0.5) }
        GradientStop { position: 0.625; color: root.at(0.625) }
        GradientStop { position: 0.75; color: root.at(0.75) }
        GradientStop { position: 0.875; color: root.at(0.875) }
        GradientStop { position: 1; color: root.at(1) }
    }
}
