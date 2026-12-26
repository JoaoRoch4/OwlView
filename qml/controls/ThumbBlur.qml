// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// What a file's pictures are drawn in, so that `blur on`
// (Preferences.blurThumbs; the user, 2026-12-26: "Adiciona um comando blur
// on/off para borrar as thumbs") hides what they show: the thumbnails, and
// the seek bar's preview ("a preview também"). Whatever draws one puts it in
// here, and what is written over it (the name, the length, the buttons)
// outside, still sharp. The player's video isn't touched: BlurVeil covers it.
// On, the pictures are drawn into a texture a few texels wide (Qt Quick's
// layer), which the GPU stretches smoothly over the frame: so few texels hold
// no detail to make out, and it costs less than a blur's shader, which reads
// many texels for each pixel. Off, there is no layer, and no cost.
Item {
    id: root

    // The texture's long side, in texels. Tried on a photo: at 12 a person
    // still showed as one, at 8 only the colours are left.
    readonly property int texels: 8
    default property alias pictures: sheet.data

    function sized(side: int): size {
        const longSide = Math.max(1, Math.max(root.width, root.height))
        return Qt.size(Math.max(1, Math.round(side * root.width / longSide)),
                       Math.max(1, Math.round(side * root.height / longSide)))
    }

    objectName: "thumbBlur"
    layer.enabled: Preferences.blurThumbs
    layer.smooth: true
    layer.textureSize: root.sized(root.texels)

    // Down to those texels in two steps, the first with its smaller levels
    // (mipmap): each texel is then the mean of all it covers. In one step it
    // is the few pixels at its middle, and in a video, which has no smaller
    // levels of its own, a white car flashed by as clear as before.
    Item {
        id: sheet

        anchors.fill: parent
        layer.enabled: Preferences.blurThumbs
        layer.smooth: true
        layer.mipmap: true
        layer.textureSize: root.sized(root.texels * 16)
    }
}
