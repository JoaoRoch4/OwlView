// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config
import io.qt.filenameprovider

// The surface under the playback controls lying over the video: a bar
// across the bottom, or (floating, Haruna's, the user's choice in
// Settings) a rounded panel off the edges that casts a shadow on the video
// (the user, 2026-11-20: "faz o retângulo flutuante emitir uma sombra";
// docs/design.md). Only the bar keeps the veil over the video (Main.qml).
Item {
    id: root

    // The floating panel's shadow (ShadowControls: how high, C++).
    readonly property ShadowControls cast: ShadowControls {}
    // The floating panel, not the bar.
    property bool floating: false
    // Full screen, the bar darker too.
    property bool fullScreen: false

    readonly property real radius: floating ? 22 : 0

    ShadowCast {
        objectName: "controlsShadow"
        anchors.fill: parent
        visible: root.floating
        radius: root.radius
        draw: root.cast
    }

    Rectangle {
        anchors.fill: parent
        // The player is dark in both themes.
        color: Config.playerColor
        opacity: root.fullScreen || root.floating ? 0.75 : 0.5
        radius: root.radius
    }
}
