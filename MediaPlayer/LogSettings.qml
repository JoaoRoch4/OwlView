// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// Settings → Log (docs/superpowers/specs/2026-12-14-janela-de-log-design.md
// §5): the level the log keeps (Preferences.logLevel, in the file and the
// window alike), and the log window itself.
ColumnLayout {
    id: root

    // The commands the window's box runs (UiMain's).
    required property AppCommands commands
    // The level's options, open under it (the panel keeps one open).
    property bool open: false

    // Preferences.logLevel's names, in the options' order. "off" writes no
    // line at all and ends the log's thread (the user, 2026-12-14: "Nao tem
    // opção pra desligar o log que consome processador").
    readonly property list<string> levels: ["off", "debug", "info", "warning", "error"]

    signal toggled()
    signal chosen()

    spacing: 2

    SettingsChoice {
        objectName: "logLevelChoice"
        Layout.fillWidth: true
        label: qsTr("Log level")
        subtitle: qsTr("The least a line must matter to be kept, in this run's file and in the window. Off keeps none and spends no processor on it.")
        options: [qsTr("Off"), qsTr("Debug"), qsTr("Info"), qsTr("Warning"), qsTr("Error")]
        current: Math.max(0, root.levels.indexOf(Preferences.logLevel))
        open: root.open
        onToggled: root.toggled()
        onPicked: (index) => {
            Preferences.logLevel = root.levels[index]
            root.chosen()
        }
    }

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
