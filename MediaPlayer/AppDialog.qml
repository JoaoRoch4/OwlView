// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects

// The app's dialogs (README §11–17): a #1b1b21 card, 16 dp round with a
// shadow, centered, at most 460 dp and the window less 32, over a white
// scrim (the design's). What goes in it is the dialog's own: put a
// ColumnLayout (spacing 12) as wide as the card.
Popup {
    id: root

    anchors.centerIn: Overlay.overlay
    width: Math.min(460, (Overlay.overlay ? Overlay.overlay.width : 460) - 32)
    padding: 20
    modal: true

    Overlay.modal: Rectangle {
        color: Qt.rgba(1, 1, 1, 0.6)
    }

    background: Item {
        RectangularShadow {
            anchors.fill: parent
            offset.y: 16
            blur: 44
            radius: 16
            color: Qt.rgba(0, 0, 0, 0.55)
        }

        Rectangle {
            anchors.fill: parent
            radius: 16
            color: "#1b1b21"
        }
    }
}
