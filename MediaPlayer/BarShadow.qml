// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Effects
import Config

// A bar's shadow on the list under it (the Vulkanic Ashes'
// gradient-bar-shadow, 2026-11-20): a 14 dp strip fading downward. It
// leaves with its bar (shown, 0 gone), never left behind. The shadow of a
// bar just above the strip, blurred down into it, as every other shadow
// in the app: RectangularShadow's falloff is worked out in its shader, so
// it fades smoothly; the strip made of gradient stops under a mask showed
// steps (the user, 2026-11-20: "suaviza as sombras, estão com um aspecto
// de escada").
Item {
    id: root

    // The bar's own place: 1 shown, 0 gone.
    property real shown: 1

    implicitHeight: 14
    visible: shown > 0
    opacity: shown
    // Only the part below the bar.
    clip: true

    RectangularShadow {
        // Past both ends, so the shadow is as deep at the edges as in the
        // middle.
        x: -blur
        y: -height
        width: root.width + 2 * blur
        height: 32
        blur: root.height * 1.4
        color: Qt.rgba(Config.shadowColor.r, Config.shadowColor.g, Config.shadowColor.b,
                       0.9 * Config.shadowStrength)
    }
}
