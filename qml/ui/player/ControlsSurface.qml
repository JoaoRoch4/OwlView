// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// The surface under the playback controls lying over the video: a bar
// across the bottom, or (floating, Haruna's, the user's choice in
// Settings) a rounded panel off the edges that casts a shadow on the video
// (the user, 2026-11-20: "faz o retângulo flutuante emitir uma sombra";
// docs/design.md). Only the bar keeps the veil over the video
// (PlayerControls). The app's glass since 2026-12-23.
Item {
    id: root

    // The floating panel's shadow (ShadowControls: how high, C++).
    readonly property ShadowControls cast: ShadowControls {}
    // The floating panel, not the bar.
    property bool floating: false
    // The app's glass in the player's tone (DrawControls, C++).
    readonly property DrawControls draw: DrawControls {
        floating: root.floating
    }

    readonly property real radius: root.draw.radius

    ShadowCast {
        objectName: "controlsShadow"
        anchors.fill: parent
        visible: root.floating
        radius: root.radius
        draw: root.cast
    }

    // No backdrop, so no blur: the video under it moves.
    GlassSurface {
        objectName: "controlsGlass"
        anchors.fill: parent
        draw: root.draw
    }

    // The settings' and the drawers' glow, along the bar's top; the panel's
    // corners are round.
    Rectangle {
        objectName: "controlsGlow"
        visible: !root.floating
        width: parent.width
        height: root.draw.glowWidth
        gradient: Gradient {
            orientation: Gradient.Horizontal

            GradientStop { position: 0; color: root.draw.glowStart }
            GradientStop { position: 1; color: root.draw.glowEnd }
        }
    }
}
