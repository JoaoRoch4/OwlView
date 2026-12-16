// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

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

    background: GlassSurface {
        draw: DrawDialog {}
        // The window's content, blurred, not the overlay the dialog is in.
        backdrop: ApplicationWindow.contentItem
    }
}
