// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import Config
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// A link to open (http, https, rtsp…, README §16): PlayerSession checks and
// opens it. The app's dialog (AppDialog: at most the window less a margin; the
// demo's was 500 px, cut off on a phone).
AppDialog {
    id: root

    required property PlayerSession session

    // A link taken (not Popup's opened()): the home screen gives way.
    signal linkOpened()

    function load() {
        if (root.session.openLink(field.text)) {
            root.linkOpened()
            root.close()
        } else {
            error.visible = true
        }
    }

    focus: true

    ColumnLayout {
        width: parent.width
        spacing: 12

        Label {
            Layout.fillWidth: true
            text: qsTr("Open a link")
            font.pixelSize: 18
            color: Config.secondaryColor
            horizontalAlignment: Text.AlignHCenter
        }

        OutlinedField {
            id: field

            Layout.fillWidth: true
            placeholderText: "https://…"
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                              | Qt.ImhNoPredictiveText
            onAccepted: root.load()  // Enter on the keyboard.
            onTextChanged: error.visible = false
        }

        Label {
            id: error

            Layout.fillWidth: true
            visible: false
            text: qsTr("That is not a link.")
            color: Config.errorColor
            font.pixelSize: 14
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8

            DialogButton {
                text: qsTr("Cancel")
                onClicked: root.close()
            }

            DialogButton {
                kind: "primary"
                text: qsTr("Open")
                enabled: field.text.trim() !== ""
                onClicked: root.load()
            }
        }
    }

    // The cursor in the field and the keyboard up at once.
    onOpened: {
        field.forceActiveFocus()
        // A QInputMethod, which qmllint only knows as a QObject.
        Keyboard.show()
    }
    onClosed: {
        field.text = ""
        error.visible = false
    }
}
