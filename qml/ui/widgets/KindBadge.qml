// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// What a thumbnail is, by its top left corner, after the square that ticks
// it: a small camera, picture or GIF and nothing else (the user, 2026-12-24:
// "Coloca só um SVG de vídeo, ou representando uma imagem, ou o SVG de GIF
// só"). White in both themes, as all that sits on a picture, over a dark
// copy of itself, which keeps it readable on a light one: no effect on the
// GPU, a grid has dozens.
Item {
    id: root

    property string extension
    property int kind: ItemKind.None
    // Which one it shows, for the tests; empty: none.
    readonly property string shows: FileIcons.kindOf(root.extension, root.kind)
    readonly property url drawing: root.shows !== "" ? "../icons/kinds/" + root.shows + ".svg" : ""

    objectName: "kindBadge"
    implicitWidth: 18
    implicitHeight: 18

    Icon {
        x: 1
        y: 1
        visible: root.shows !== ""
        source: root.drawing
        size: root.width
        tint: "#cc121212"
    }

    Icon {
        visible: root.shows !== ""
        source: root.drawing
        size: root.width
        tint: "transparent"
    }
}
