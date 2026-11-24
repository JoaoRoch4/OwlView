// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Effects
import Config

// What sets the home rail apart from the content under it (the user,
// 2026-11-20: "tira o véu do trilho e use sombra"; docs/design.md): its
// shadow, away from the light (shadow-rail), which widens, narrows and
// leaves with it and deepens as it opens, to a drawer's blur; no veil
// darkens the content. While it is open, a tap on the content folds it.
// It fills the rail's parent, under the rail.
Item {
    id: root

    required property HomeRail rail

    MouseArea {
        objectName: "railFold"
        anchors.fill: parent
        visible: root.rail.shown > 0
        onClicked: root.rail.expanded = false
    }

    RectangularShadow {
        objectName: "railShadow"

        // 0 folded, 1 open.
        readonly property real open: Math.max(0, root.rail.shown)

        x: root.rail.x
        y: root.rail.y
        width: root.rail.width
        height: root.rail.height
        visible: root.rail.width > 0
        offset.x: 10 + 4 * open
        blur: 18 + 14 * open
        color: Qt.rgba(Config.shadowColor.r, Config.shadowColor.g, Config.shadowColor.b,
                       Config.shadowStrength)
        opacity: Math.min(1, root.rail.shown + 1)
    }
}
