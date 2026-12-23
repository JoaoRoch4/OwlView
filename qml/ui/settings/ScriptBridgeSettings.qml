// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// The settings' Image Board Helper section (SettingsPanel, under its title):
// the userscript's server switched on and off, and while on, the address to
// type into the script, what the last request did, and a new address (the
// old one stops answering); the debug bridge's switch; the server's log and the script's (BridgeLogWindow);
// then the tags of the files already kept (TagScan). The server is
// ScriptBridge's; tests/tst_ui_scriptbridge taps it by its objectNames.
ColumnLayout {
    id: root

    required property BridgeServer server

    spacing: 2

    SettingsToggle {
        objectName: "bridgeToggle"
        Layout.fillWidth: true
        label: qsTr("Server for the userscript")
        subtitle: !Preferences.scriptBridge
                  ? qsTr("Downloads sent from the browser with the site's fast link, their progress shown there.")
                  : root.server.listening
                    ? qsTr("On; a notification keeps it answering while you are in the browser.")
                    : root.server.error
        on: Preferences.scriptBridge
        onFlipped: Preferences.scriptBridge = !Preferences.scriptBridge
    }

    // The server's log and the script's own (BridgeLogWindow; the user,
    // 2026-12-16: "Crie uma janela de log do script"). Also while off: why
    // it failed to listen is there.
    DialogButton {
        objectName: "bridgeOpenLog"
        Layout.leftMargin: 4
        Layout.bottomMargin: 4
        text: qsTr("Userscript log")
        onClicked: bridgeLog.open()
    }

    BridgeLogWindow {
        id: bridgeLog
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        visible: Preferences.scriptBridge
        spacing: 4

        Label {
            Layout.fillWidth: true
            text: qsTr("Address (the script's “App address”)")
            color: CaptionText.color
            font: CaptionText.font
        }

        Label {
            objectName: "bridgeAddress"
            Layout.fillWidth: true
            text: Preferences.bridgeAddress
            textFormat: Text.PlainText
            color: MonoText.color
            font: MonoText.font
            wrapMode: Text.WrapAnywhere
        }

        // The server's own page in Firefox, where the script takes the
        // address by itself (the user, 2026-12-23).
        DialogButton {
            objectName: "bridgeConnect"
            text: qsTr("Connect the script")
            kind: "primary"
            enabled: root.server.listening
            onClicked: root.server.connectScript()
        }

        RowLayout {
            spacing: 8

            DialogButton {
                id: copyButton

                property bool copied: false

                objectName: "bridgeCopy"
                text: copied ? qsTr("Copied") : qsTr("Copy")
                onClicked: {
                    Clipboard.setText(Preferences.bridgeAddress)
                    copyButton.copied = true
                    copiedTimer.restart()
                }

                Timer {
                    id: copiedTimer

                    // How long the note stays (FadeAnim: Animations).
                    readonly property FadeAnim anim: FadeAnim {}

                    interval: copiedTimer.anim.waitDuration
                    onTriggered: copyButton.copied = false
                }
            }

            // Nothing answers at the old one any more: the script needs the new.
            DialogButton {
                objectName: "bridgeNewAddress"
                text: qsTr("New address")
                onClicked: {
                    Preferences.newBridgeAddress()
                    copyButton.copied = false
                }
            }
        }

        // What the notification says: the last request, the downloads under
        // way.
        Label {
            objectName: "bridgeStatus"
            Layout.fillWidth: true
            visible: root.server.listening
            text: root.server.status
            color: CaptionText.color
            font: CaptionText.font
            wrapMode: Text.Wrap
        }
    }

    // The debug bridge, the other server (the user, 2026-12-23: "adiciona um
    // toggle no menu para ligar ou desligar esse servidor de debug, porque só
    // tem o toggle do IBH"). Its token is not shown: the agent reads it by
    // adb or Shizuku, which no other app can.
    SettingsToggle {
        objectName: "debugBridgeToggle"
        Layout.fillWidth: true
        Layout.topMargin: 8
        label: qsTr("Debug server for agents")
        subtitle: !root.server.debugOn
                  ? qsTr("Lets Claude, on this phone, read the app's log and use the app. Off, nobody can.")
                  : root.server.debugPort > 0
                    ? qsTr("On %1:%2; the agent finds it, and its token, by adb or Shizuku.").arg(root.server.debugHost).arg(root.server.debugPort)
                    : root.server.debugError
        on: root.server.debugOn
        onFlipped: root.server.switchDebug(!root.server.debugOn)
    }

    // The tags of the files already kept (TagScan): each rule34 file without
    // its tags' kinds gets them from the site's API, with the key the script
    // sends; into the file and the search's database.
    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        Layout.topMargin: 12
        spacing: 4

        Label {
            Layout.fillWidth: true
            text: qsTr("Tags of the files you have")
            color: CaptionText.color
            font: CaptionText.font
        }

        Label {
            objectName: "tagScanStatus"
            Layout.fillWidth: true
            text: !TagScan.hasKey
                  ? qsTr("Needs rule34's API key: the script sends it while this server is on and the site is open.")
                  : TagScan.running || TagScan.total > 0
                    ? qsTr("%1 of %2 files checked · %3 tagged").arg(TagScan.checked).arg(TagScan.total).arg(TagScan.tagged)
                    : qsTr("Each rule34 file without its tags' kinds gets them from the site's API, by its post or its md5.")
            textFormat: Text.PlainText
            color: CaptionText.color
            font: CaptionText.font
            wrapMode: Text.Wrap
        }

        DialogButton {
            objectName: "tagScanButton"
            text: TagScan.running ? qsTr("Stop") : qsTr("Fetch tags")
            kind: "primary"
            enabled: TagScan.hasKey
            onClicked: {
                if (TagScan.running)
                    TagScan.stop()
                else
                    TagScan.start()
            }
        }
    }
}
