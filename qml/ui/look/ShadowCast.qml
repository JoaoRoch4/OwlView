// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import io.qt.filenameprovider

// A shadow as a real one, drawn (the user's request of 2026-11-28: "a sombra
// não é só uma cor mas range dinâmico, igual uma sombra real"): the layers
// draw.shadows holds (C++: Render, from how high the thing stands), each a
// RectangularShadow over this item's shape. The contact shade close under
// it, dark and sharp; the cast shadow away from the lamp, further, softer
// and fainter the higher. It only draws: every value is C++'s. Put it
// under the thing, filling it.
Item {
    id: root

    // What casts it: a window's kind (DrawDialog…) or a Shadow (ShadowTile…).
    required property Draw draw
    // The thing's corners.
    property real radius: 0
    // The thing's own place: 1 shown, 0 gone.
    property real shown: 1

    Repeater {
        model: root.draw.shadows

        RectangularShadow {
            id: layer

            required property shadowLayer modelData

            anchors.fill: parent
            offset.x: layer.modelData.offset.x
            offset.y: layer.modelData.offset.y
            blur: layer.modelData.blur
            spread: layer.modelData.spread
            radius: root.radius
            color: layer.modelData.color
            opacity: root.shown
        }
    }
}
