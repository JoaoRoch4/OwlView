// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// What a thumbnail's pictures are drawn in, so that `blur on`
// (Preferences.blurThumbs; the user, 2026-12-26: "Adiciona um comando blur
// on/off para borrar as thumbs") hides what they show. Whatever draws a
// thumbnail puts its pictures in one, and what is written over them (the
// name, the length, the buttons) outside it, still sharp.
// On, the pictures are drawn into a texture a few texels wide (Qt Quick's
// layer), which the GPU stretches smoothly over the frame: so few texels
// hold no detail to make out, and it costs less than a blur's shader, which
// reads many texels for each pixel. Off, there is no layer, and no cost.
Item {
    id: root

    // The texture's long side, in texels. Tried on a photo: at 12 a person
    // still showed as one, at 8 only the colours are left.
    readonly property int texels: 8
    readonly property real longSide: Math.max(1, Math.max(root.width, root.height))

    objectName: "thumbBlur"
    layer.enabled: Preferences.blurThumbs
    layer.smooth: true
    layer.textureSize: Qt.size(Math.max(1, Math.round(root.texels * root.width / root.longSide)),
                               Math.max(1, Math.round(root.texels * root.height / root.longSide)))
}
