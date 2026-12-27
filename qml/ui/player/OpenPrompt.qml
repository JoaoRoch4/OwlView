// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The empty player's "Click here to open media file" (out of UiMain.qml since
// 2026-12-27). Gone while something lies over it: a TapHandler takes a tap
// together with what is on top, and one in the middle of Home opened its tile
// and the file drawer too.
Label {
    id: root

    // The player has nothing to show.
    required property bool offered
    // Home, a drawer or a window lies over it.
    required property bool covered

    signal chosen()

    visible: root.offered && !root.covered
    text: qsTr("Click <font color=\"%1\">here</font> to open media file.").arg(Config.highlightColor)
    font: PromptText.font
    color: PromptText.color

    TapHandler {
        onTapped: root.chosen()
    }
}
