// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// A new name (README §11): the old one in an outlined field with its base
// selected (not the extension), Cancel and Rename (disabled while blank);
// Enter renames too.
AppDialog {
    id: root

    property string name

    signal renamed(string name)

    function accept() {
        if (field.text.trim() === "")
            return
        root.close()
        root.renamed(field.text)
    }

    onOpened: {
        field.text = root.name
        const dot = root.name.lastIndexOf(".")
        field.select(0, dot > 0 ? dot : root.name.length)
        field.forceActiveFocus()
        Keyboard.show()
    }

    ColumnLayout {
        width: parent.width
        spacing: 12

        Label {
            Layout.bottomMargin: 4
            text: qsTr("Rename")
            color: Config.secondaryColor
            font.pixelSize: 18
            font.bold: true
        }

        OutlinedField {
            id: field

            objectName: "renameField"
            Layout.fillWidth: true
            Layout.bottomMargin: 4
            inputMethodHints: Qt.ImhNoPredictiveText
            onAccepted: root.accept()
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8

            DialogButton {
                text: qsTr("Cancel")
                onClicked: root.close()
            }

            DialogButton {
                objectName: "renameConfirm"
                kind: "primary"
                text: qsTr("Rename")
                enabled: field.text.trim() !== ""
                onClicked: root.accept()
            }
        }
    }
}
