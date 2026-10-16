// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// A link to open (http, https, rtsp…): PlayerSession checks and opens it. At
// most the window's width less a margin (a phone is 360 dp wide; the demo's
// was 500 px, cut off there), dark like the panels.
Popup {
    id: root

    required property PlayerSession session

    function load() {
        if (root.session.openLink(field.text)) {
            root.close()
        } else {
            error.visible = true
        }
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min(460, (parent ? parent.width : 460) - 32)
    padding: 20
    modal: true
    focus: true

    background: Rectangle {
        color: Qt.rgba(0.07, 0.07, 0.09, 0.95)
        radius: 16
    }

    ColumnLayout {
        width: parent.width
        spacing: 12

        Label {
            Layout.fillWidth: true
            text: qsTr("Open a link")
            font.pixelSize: 18
            color: "white"
            horizontalAlignment: Text.AlignHCenter
        }

        TextField {
            id: field

            Layout.fillWidth: true
            placeholderText: "https://…"
            font.pixelSize: 16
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
            color: "#FF6B6B"
            font.pixelSize: 14
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8

            Button {
                text: qsTr("Cancel")
                flat: true
                onClicked: root.close()
            }

            Button {
                text: qsTr("Open")
                highlighted: true
                enabled: field.text.trim() !== ""
                onClicked: root.load()
            }
        }
    }

    // The cursor in the field and the keyboard up at once.
    onOpened: {
        field.forceActiveFocus()
        // A QInputMethod, which qmllint only knows as a QObject.
        Qt.inputMethod.show() // qmllint disable missing-property
    }
    onClosed: {
        field.text = ""
        error.visible = false
    }
}
