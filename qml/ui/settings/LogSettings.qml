// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// Settings → Log (docs/superpowers/specs/2026-12-14-janela-de-log-design.md
// §5): the log window's button. The log's level is chosen in the window
// itself, by its level boxes (the user, 2026-12-14: "tira aquela escolha
// nos configs deixa só no modal").
ColumnLayout {
    id: root

    // The commands the window's box runs (UiMain's).
    required property AppCommands commands

    spacing: 2

    DialogButton {
        objectName: "openLog"
        Layout.leftMargin: 4
        Layout.topMargin: 8
        kind: "primary"
        text: qsTr("Open the log")
        onClicked: logWindow.open()
    }

    LogWindow {
        id: logWindow

        commands: root.commands
    }
}
