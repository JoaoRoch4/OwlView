// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// Under the Permissions rows (SettingsPanel), what the user's AutorTodo
// asks: "Abrir as permissões na interface do android", "botão de reiniciar
// as permissões, e também outro para redefinir o app". Both resets close
// the app, so each asks first and says what goes.
ColumnLayout {
    id: root

    required property AppAccess access

    spacing: 8

    DialogButton {
        objectName: "openAppPage"
        Layout.leftMargin: 4
        Layout.topMargin: 8
        text: qsTr("Open in Android's settings")
        kind: "primary"
        onClicked: root.access.run("appPage")
    }

    DialogButton {
        objectName: "resetPermissions"
        Layout.leftMargin: 4
        text: qsTr("Reset the permissions")
        onClicked: confirmPermissions.open()
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        text: qsTr("Takes back what Android asked about in the app and closes it. The accesses with a screen of their own, All files among them, are only switched off there.")
        color: CaptionText.color
        font: CaptionText.font
        wrapMode: Text.Wrap
    }

    DialogButton {
        objectName: "resetApp"
        Layout.leftMargin: 4
        kind: "danger"
        text: qsTr("Reset the app")
        onClicked: confirmApp.open()
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        text: qsTr("Erases the playlists, the history, the positions and the settings. Your files stay.")
        color: CaptionText.color
        font: CaptionText.font
        wrapMode: Text.Wrap
    }

    ConfirmDialog {
        id: confirmPermissions

        objectName: "confirmPermissions"
        danger: false
        question: qsTr("Reset the permissions? The app closes, and asks for them again when you open it.")
        confirmText: qsTr("Reset")
        onConfirmed: root.access.run("resetPermissions")
    }

    ConfirmDialog {
        id: confirmApp

        objectName: "confirmApp"
        question: qsTr("Reset the app? The playlists, the history, the positions, the settings and the permissions are erased for good, and the app closes. Your videos and pictures stay.")
        confirmText: qsTr("Erase everything")
        onConfirmed: root.access.run("resetApp")
    }
}
