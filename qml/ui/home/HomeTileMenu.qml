// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config

// The ⋮ in a home screen tile's top right corner: a tap there opens the
// item menu, so a hold on the picture stays the preview's. Drawn only; the
// tile's TapHandler tells a tap on it apart (HomeTile.inMenu), as MediaTile
// does its ✕. Plain (no circle) at the end of a line or a row.
Rectangle {
    // The corner a tap counts in, wider than the circle drawn.
    readonly property int touchSize: 44
    property bool plain: false

    width: 28
    height: 28
    radius: 14
    color: plain ? "transparent" : Config.overlayColor

    Image {
        anchors.centerIn: parent
        width: 20
        height: 20
        source: "../icons/more_vert.svg"
        sourceSize.width: 40
        sourceSize.height: 40
    }
}
