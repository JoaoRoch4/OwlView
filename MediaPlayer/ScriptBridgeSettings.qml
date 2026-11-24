// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The settings' Image Board Helper section (SettingsPanel, under its title):
// the userscript's server switched on and off, and while on, the token to
// paste into the script, what the last request did, and a new token (the old
// one stops working). The server is ScriptBridge's; tests/tst_ui_scriptbridge
// taps it by its objectNames.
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
                    ? qsTr("On 127.0.0.1:%1; a notification keeps it answering while you are in the browser.").arg(root.server.port)
                    : root.server.error
        on: Preferences.scriptBridge
        onFlipped: Preferences.scriptBridge = !Preferences.scriptBridge
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        visible: Preferences.scriptBridge
        spacing: 4

        Label {
            Layout.fillWidth: true
            text: qsTr("Token (the script's “App token”)")
            color: Config.secondaryTextColor
            font.pixelSize: 12
        }

        Label {
            objectName: "bridgeToken"
            Layout.fillWidth: true
            text: Preferences.bridgeToken
            textFormat: Text.PlainText
            color: Config.secondaryColor
            font.family: "monospace"
            font.pixelSize: 13
            wrapMode: Text.WrapAnywhere
        }

        RowLayout {
            spacing: 8

            DialogButton {
                id: copyButton

                property bool copied: false

                objectName: "bridgeCopy"
                text: copied ? qsTr("Copied") : qsTr("Copy")
                kind: "primary"
                onClicked: {
                    Clipboard.setText(Preferences.bridgeToken)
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

            // The old token stops working: paste the new one into the script.
            DialogButton {
                objectName: "bridgeNewToken"
                text: qsTr("New token")
                onClicked: {
                    Preferences.newBridgeToken()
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
            color: Config.secondaryTextColor
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }
    }
}
