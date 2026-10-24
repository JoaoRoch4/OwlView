// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config

// A drawer header's button: a 20 dp icon in a 32 × 36 cell, lit while its
// mode is on (the search open, the tab shown). It narrows, down to 24, when
// the header has too many for the drawer's width.
AbstractButton {
    id: control

    property url source
    // The icon's color, for icons drawn in currentColor; transparent keeps
    // the SVG's own (white).
    property color tint: "transparent"
    property bool active: false

    implicitWidth: 32
    implicitHeight: 36
    Layout.preferredWidth: 32
    Layout.minimumWidth: 24
    Layout.maximumWidth: 32
    Layout.fillWidth: true
    Layout.preferredHeight: 36
    opacity: enabled ? 1 : 0.45

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            source: control.source
            tint: control.tint
        }
    }

    background: Rectangle {
        radius: 4
        color: control.active ? Config.currentLineColor : "transparent"

        // Pressed: a circle as wide as the cell is short (README §1).
        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width, parent.height)
            height: width
            radius: width / 2
            color: Qt.rgba(1, 1, 1, 0.12)
            visible: control.down
        }
    }
}
