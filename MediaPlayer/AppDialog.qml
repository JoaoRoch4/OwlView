// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import Config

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
    // Android's Back closes it (it has the focus), not what lies under it.
    focus: true

    // Dark behind a dialog, never light (dialogScrimColor).
    Overlay.modal: Rectangle {
        color: Config.dialogScrimColor
    }

    background: Item {
        // Its shadow falls away from the light, right and down.
        RectangularShadow {
            anchors.fill: parent
            offset.x: 8
            offset.y: 16
            blur: 44
            radius: 16
            color: Qt.rgba(0, 0, 0, 0.55)
        }

        // Frosted glass over the screen (the Vulkanic Ashes, 2026-11-20):
        // the window's content, blurred, not the overlay the dialog is in.
        GlassSurface {
            id: glass

            anchors.fill: parent
            radius: 16
            backdrop: ApplicationWindow.contentItem
            tint: Config.dialogGlassColor
            opaqueColor: Config.dialogColor
        }

        // Lit from the top (gradient-dialog: vulkan-navy falling to the
        // surface within 120 dp).
        Rectangle {
            anchors.fill: parent
            radius: 16
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(29 / 255, 45 / 255, 70 / 255, 0.9) }
                GradientStop {
                    position: Math.min(1, 120 / Math.max(1, glass.height))
                    color: Qt.rgba(29 / 255, 45 / 255, 70 / 255, 0)
                }
            }
        }
    }
}
