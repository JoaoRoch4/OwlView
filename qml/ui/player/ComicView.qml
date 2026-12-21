// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import Config
import io.qt.filenameprovider

// A long picture (PlayerSession.imageLong: a webtoon's strip) at the screen's
// width, scrolled down (the user's request, 2026-10-25). Drawn in blocks of
// 256 rows, each its own Image: a whole strip, 720 × 27 000 pixels and more,
// is past what a texture may be. StripReader reads them from the file at the
// view's width in one pass, top to bottom (2026-12-20: "faz um leitor em c++
// que constroi em blocos de 256"), only those near the screen. A tap is the
// player's (the controls), a swipe sideways the next or previous entry.
ListView {
    id: root

    required property url source
    // As shown; its shape sets the strips' height.
    required property size imageSize

    // The picture's width and height in pixels at the view's width.
    readonly property int pixelWidth: Math.round(width * Screen.devicePixelRatio)
    readonly property int pixelHeight: imageSize.width > 0
                                       ? Math.round(pixelWidth * imageSize.height / imageSize.width)
                                       : 0
    readonly property int strip: StripImages.rows

    signal tapped()
    signal swipedNext()
    signal swipedPrevious()

    model: pixelWidth > 0 ? Math.ceil(pixelHeight / strip) : 0
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity
    // A screen of strips ahead, decoded before the finger gets there.
    cacheBuffer: Math.round(height)

    onSourceChanged: positionViewAtBeginning()

    delegate: Image {
        required property int index

        readonly property int firstRow: index * root.strip
        readonly property int rows: Math.min(root.strip, root.pixelHeight - firstRow)

        width: root.width
        height: rows / Screen.devicePixelRatio
        source: StripImages.block(root.source, root.pixelWidth, root.pixelHeight, index)
        fillMode: Image.Stretch
        asynchronous: true
        smooth: true
    }

    TapHandler {
        onTapped: root.tapped()
    }

    // Sideways past 80 dp: the next entry to the left, the previous one to the
    // right, as the video's swipes; the list keeps the vertical drags.
    DragHandler {
        id: swipe

        // The last translation while active (read when the finger lifts).
        property real moved: 0

        target: null
        yAxis.enabled: false
        onActiveTranslationChanged: {
            if (swipe.active)
                swipe.moved = swipe.activeTranslation.x
        }
        onActiveChanged: {
            if (swipe.active) {
                swipe.moved = 0
                return
            }
            if (swipe.moved < -80)
                root.swipedNext()
            else if (swipe.moved > 80)
                root.swipedPrevious()
        }
    }
}
