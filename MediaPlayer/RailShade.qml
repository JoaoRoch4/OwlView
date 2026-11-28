// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config
import io.qt.filenameprovider

// What sets the home rail apart from the content under it (the user,
// 2026-11-20: "tira o véu do trilho e use sombra"; docs/design.md): its
// shadow, away from the light (shadow-rail), which widens, narrows and
// leaves with it and deepens as it opens, to a drawer's blur; no veil
// darkens the content. While it is open, a tap on the content folds it.
// It fills the rail's parent, under the rail.
Item {
    id: root

    required property HomeRail rail
    // The rail's shadow, higher as it opens (ShadowRail, C++); away from
    // the lamp since 2026-11-28 (until then to the right, over the screen).
    readonly property ShadowRail cast: ShadowRail {
        open: root.rail.shown
    }

    MouseArea {
        objectName: "railFold"
        anchors.fill: parent
        visible: root.rail.shown > 0
        onClicked: root.rail.expanded = false
    }

    ShadowCast {
        objectName: "railShadow"

        x: root.rail.x
        y: root.rail.y
        width: root.rail.width
        height: root.rail.height
        visible: root.rail.width > 0
        draw: root.cast
        shown: root.cast.fade
    }
}
