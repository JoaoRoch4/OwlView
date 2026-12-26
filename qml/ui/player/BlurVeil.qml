// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// `blur on` over the player (Preferences.blurThumbs; the user, 2026-12-26:
// "deixa a mesma renderização do vídeo, só coloca um efeito de borrado na
// frente"): a veil that covers backdrop with a blurred copy of it. What is
// under it is drawn as ever, straight to the screen, and knows nothing of it.
// The copy is taken small, each frame, and stretched smoothly: at 8 texels on
// its long side only the colours are left. It gets there in two steps, the
// first with its smaller levels (mipmap), so each texel is the mean of all it
// covers; in one step it was the few pixels at its middle, and a white car in
// a video flashed by as clear as before.
Item {
    id: root

    // What it hides, the veil's own size.
    required property Item backdrop
    // Something else hides it already (Home): nothing is copied.
    property bool idle: false
    readonly property bool shown: Preferences.blurThumbs && !root.idle

    function sized(side: int): size {
        const longSide = Math.max(1, Math.max(root.width, root.height))
        return Qt.size(Math.max(1, Math.round(side * root.width / longSide)),
                       Math.max(1, Math.round(side * root.height / longSide)))
    }

    visible: root.shown

    ShaderEffectSource {
        id: smaller

        anchors.fill: parent
        sourceItem: root.shown ? root.backdrop : null
        textureSize: root.sized(128)
        mipmap: true
        smooth: true
    }

    // Nothing sharp shows through where the copy is clear, by a video's bars.
    Rectangle {
        anchors.fill: parent
        color: Colors.playerColor
    }

    ShaderEffectSource {
        objectName: "blurredCopy"
        anchors.fill: parent
        sourceItem: root.shown ? smaller : null
        textureSize: root.sized(8)
        smooth: true
    }
}
