// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config

// An SVG icon at its size, all in tint (Config.paintIcon): the folders and
// the drawers' inactive tabs are grey. By default Config.iconTint: the SVG's white in dark, the ink
// in light; an icon on a surface dark in both themes (the player, a picture's
// overlay) says tint: "transparent". The colour is in the picture itself,
// with no effect on the GPU (one each until 2026-12-23).
Item {
    id: root

    property url source
    property int size: 20
    // Transparent: the icon's own colors, as the theme has them.
    property color tint: Config.iconTint

    implicitWidth: size
    implicitHeight: size

    Image {
        anchors.fill: parent
        // Resolved here: "../icons/x.svg" comes as written, and Icons only
        // paints a file's whole address (0.1.113 left those unpainted).
        source: Config.paintIcon(Qt.resolvedUrl(root.source), root.tint)
        sourceSize.width: root.size
        sourceSize.height: root.size
        fillMode: Image.PreserveAspectFit
    }
}
