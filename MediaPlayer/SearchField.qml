// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material

// The search box of the playlist and the file browser: what is typed filters
// the list (in C++); ✕ clears it. Dark, for the translucent panels.
TextField {
    id: root

    leftPadding: 36
    rightPadding: clear.visible ? 40 : 12
    font.pixelSize: 15
    color: "white"
    placeholderTextColor: "#9a9a9a"
    inputMethodHints: Qt.ImhNoPredictiveText
    Material.containerStyle: Material.Filled

    Label {
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        text: "⌕"
        color: "#9a9a9a"
        font.pixelSize: 20
    }

    ToolButton {
        id: clear

        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        visible: root.text !== ""
        text: "✕"
        font.pixelSize: 16
        Material.foreground: "white"
        onClicked: root.clear()
    }
}
