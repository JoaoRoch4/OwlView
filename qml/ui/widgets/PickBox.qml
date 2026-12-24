// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config
import io.qt.filenameprovider

// The small square in a thumbnail's left corner (the user, 2026-12-24: "cria
// um quadradinho no canto esquerdo para operações de arquivos em escala"):
// empty, or ticked when its file is in the Selection (C++). Only drawn here:
// the tile's own TapHandler asks pressed() and toggles, as with its ⋮. Empty
// it is the square's line alone, the picture seen through it (the user, the
// same day: "colocou um fundo preto nele, era para ser só a forma do
// quadrado"): white, with a hairline of shade around it for a white picture.
Rectangle {
    id: root

    required property url source
    // The corner a tap counts in, wider than the square drawn.
    readonly property int touchSize: 44
    readonly property bool picked: Selection.revision >= 0 && Selection.has(root.source)

    // Whether (x, y) of item is in that corner, which is the square's middle
    // reached out to touchSize.
    function pressed(item: Item, x: real, y: real): bool {
        if (!root.visible)
            return false
        const at = root.mapFromItem(item, x, y)
        const out = (root.touchSize - root.width) / 2
        return at.x >= -out && at.x <= root.width + out
               && at.y >= -out && at.y <= root.height + out
    }

    objectName: "pickBox"
    width: 20
    height: 20
    radius: 4
    color: root.picked ? Config.highlightColor : "transparent"
    border.width: root.picked ? 0 : 1.5
    border.color: "white"
    Accessible.role: Accessible.CheckBox
    Accessible.name: qsTr("Select")
    Accessible.checked: root.picked

    Rectangle {
        anchors.fill: parent
        anchors.margins: -1
        visible: !root.picked
        radius: root.radius + 1
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(18 / 255, 18 / 255, 18 / 255, 0.45)
    }

    Icon {
        anchors.centerIn: parent
        visible: root.picked
        size: 16
        source: "../icons/check.svg"
        tint: Config.mainColor
    }
}
