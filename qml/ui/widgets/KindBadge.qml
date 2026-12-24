// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// What a thumbnail is, by its top left corner, after the square that ticks
// it: a small camera, picture or GIF and nothing else (the user, 2026-12-24:
// "Coloca só um SVG de vídeo, ou representando uma imagem, ou o SVG de GIF
// só").
ShadowedIcon {
    id: root

    property string extension
    property int kind: ItemKind.None
    // Which one it shows, for the tests; empty: none.
    readonly property string shows: FileIcons.kindOf(root.extension, root.kind)

    objectName: "kindBadge"
    size: 18
    visible: root.shows !== ""
    source: root.shows !== "" ? Qt.resolvedUrl("../icons/kinds/" + root.shows + ".svg") : ""
}
