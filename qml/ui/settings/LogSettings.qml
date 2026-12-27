// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// Settings → Log (docs/superpowers/specs/2026-12-14-janela-de-log-design.md
// §5): the switches for the app's log and the userscript's, and the log
// window's button. The log's level is chosen in the window
// itself, by its level boxes (the user, 2026-12-14: "tira aquela escolha
// nos configs deixa só no modal").
ColumnLayout {
    id: root

    // The commands the window's box runs (UiMain's).
    required property AppCommands commands

    spacing: 2

    // Whether the app writes a log at all, kept (the user, 2026-12-18: "um
    // toggle nas configurações que é para o app gerar log ou não e salva");
    // on, at the last level picked in the window.
    SettingsToggle {
        objectName: "appLogToggle"
        Layout.fillWidth: true
        label: qsTr("Write the app's log")
        subtitle: qsTr("Off, nothing is written and the log costs no processor.")
        on: Preferences.appLog
        onFlipped: Preferences.appLog = !Preferences.appLog
    }

    // Whether Android's own log of the app joins it.
    SettingsToggle {
        objectName: "logcatToggle"
        Layout.fillWidth: true
        label: qsTr("Capture Android's log")
        subtitle: qsTr("What the system logs about the app (logcat) joins the log.")
        on: Preferences.captureLogcat
        onFlipped: Preferences.captureLogcat = !Preferences.captureLogcat
    }

    // Whether the userscript's log (sent to the app's server) is received.
    SettingsToggle {
        objectName: "scriptLogToggle"
        Layout.fillWidth: true
        label: qsTr("Receive the userscript's log")
        subtitle: qsTr("The lines the Image Board Helper sends join the app's log.")
        on: Preferences.scriptLog
        onFlipped: Preferences.scriptLog = !Preferences.scriptLog
    }

    DialogButton {
        objectName: "openLog"
        Layout.leftMargin: 4
        Layout.topMargin: 8
        kind: "primary"
        text: qsTr("Open the log")
        onClicked: logWindow.open()
    }

    // Only the debuggable apps can profile themselves (the user, 2026-12-27:
    // "Coloca também um profiler dentro dos apps de debug"). Its window is
    // UiMain's: it stays while the app is used.
    DialogButton {
        objectName: "openProfiler"
        Layout.leftMargin: 4
        Layout.topMargin: 8
        visible: Profiler.available
        text: qsTr("Open the profiler")
        onClicked: Profiler.openWindow()
    }

    LogWindow {
        id: logWindow

        commands: root.commands
    }
}
