// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import Config
import io.qt.filenameprovider

// A long picture (a comic's or a webtoon's strip, HomeItem.longPicture) at
// its frame's width in pixels, as the Image Board Helper's feed shows a
// comic's sample at the column's width (the user, 2026-12-20: "Deixa nitido
// no mosaico", "Igual no ibh"): its thumbnail page, sized by the long side,
// is a few dozen pixels wide and blurs. Drawn as ComicView draws it, in
// blocks of 256 rows at the width that StripReader reads from the file in one
// pass, top to bottom (2026-12-20: "faz um leitor em c++ que constroi em
// blocos de 256"), each asked a third of a screen ahead and let go a list's
// kept screen away (OnScreenImage's keptScreens), so a scroll back and forth
// doesn't ask a block over and over. The frame's height is the picture's
// shape at its width (MasonryLayout); what is under it shows until a block
// came.
Item {
    id: root

    objectName: "longPicture"
    // The file; empty: nothing.
    required property url picture
    // The picture's width and height in pixels at the frame's size.
    readonly property int pixelWidth: Math.round(root.width * Screen.devicePixelRatio)
    readonly property int pixelHeight: Math.round(root.height * Screen.devicePixelRatio)
    readonly property int strip: StripImages.rows

    visible: root.picture.toString() !== ""

    Repeater {
        model: root.visible && root.pixelWidth > 0 ? Math.ceil(root.pixelHeight / root.strip) : 0

        delegate: OnScreenImage {
            required property int index
            readonly property int firstRow: index * root.strip
            readonly property int rows: Math.min(root.strip, root.pixelHeight - firstRow)

            objectName: "longStrip" + index
            y: firstRow / Screen.devicePixelRatio
            width: root.width
            height: rows / Screen.devicePixelRatio
            picture: StripImages.block(root.picture, root.pixelWidth, root.pixelHeight, index)
            keep: false
            keptScreens: Config.listScreensKept
            fillMode: Image.Stretch
            smooth: true
            // At the frame's pixels already: no smaller levels to make.
            mipmap: false
        }
    }
}
