// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// A yes/no (README §11, §17): the question, then Cancel and the action,
// red when it can't be undone (danger), grey otherwise ("Clear the
// playlist?"). Named, its buttons are too: <objectName>No and
// <objectName>Yes, for the screen tests.
AppDialog {
    id: root

    property string question
    property string confirmText
    property bool danger: true

    signal confirmed()

    ColumnLayout {
        width: parent.width
        spacing: 12

        Label {
            Layout.fillWidth: true
            Layout.bottomMargin: 4
            text: root.question
            color: TitleText.color
            font: root.danger ? NameText.font : TitleText.font
            lineHeight: 1.4
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8

            DialogButton {
                objectName: root.objectName !== "" ? root.objectName + "No" : ""
                text: qsTr("Cancel")
                onClicked: root.close()
            }

            DialogButton {
                objectName: root.objectName !== "" ? root.objectName + "Yes" : ""
                kind: root.danger ? "danger" : "primary"
                text: root.confirmText
                onClicked: {
                    root.close()
                    root.confirmed()
                }
            }
        }
    }
}
