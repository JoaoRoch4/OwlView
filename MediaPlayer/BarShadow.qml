// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// A bar's shadow on the list under it (the Vulkanic Ashes'
// gradient-bar-shadow, 2026-11-20): a 14 dp strip fading downward. It
// leaves with its bar (shown, 0 gone), never left behind. The shadow of a
// bar just above the strip, blurred down into it, as every other shadow
// in the app (ShadowCast: RectangularShadow's falloff is worked out in its
// shader, so it fades smoothly; the strip made of gradient stops under a
// mask showed steps, the user, 2026-11-20: "suaviza as sombras, estão com
// um aspecto de escada"). How high a bar stands, and so its shadow's range
// away from the lamp, is C++'s (ShadowBar, 2026-11-28).
Item {
    id: root

    // The bar's own place: 1 shown, 0 gone.
    property real shown: 1
    readonly property ShadowBar cast: ShadowBar {}

    implicitHeight: 14
    visible: shown > 0
    opacity: shown
    // Only the part below the bar.
    clip: true

    // The bar, just above the strip, past both ends so the shadow is as
    // deep at the edges as in the middle.
    ShadowCast {
        x: -root.cast.shadowBlur
        y: -32
        width: root.width + 2 * root.cast.shadowBlur
        height: 32
        draw: root.cast
    }
}
