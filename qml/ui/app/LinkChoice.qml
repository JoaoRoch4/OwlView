// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import io.qt.filenameprovider

// A web link another app opened (AutorTodo, 2026-11-28: "quando abrir um
// link abre um modal perguntando se é pra baixar ou assistir com exceção do
// IBH"): watch it now, or download it. Which links ask is C++'s
// (linkprompt.h: not a file, not the Image Board Helper's); UiMain plays or
// downloads what is chosen. The two choices stacked, each its whole width
// (three pills in a row don't fit a phone's 360 dp), Cancel under them.
AppDialog {
    id: root

    // The link asked about, and the title it came with (may be empty).
    property url link
    property string title

    signal watchChosen(url link, string title)
    signal downloadChosen(url link)

    // Opens it for link.
    function ask(link: url, title: string) {
        root.link = link
        root.title = title
        root.open()
    }

    objectName: "linkChoice"

    ColumnLayout {
        width: parent.width
        spacing: 12

        Label {
            Layout.fillWidth: true
            text: qsTr("Watch it now, or download it?")
            color: TitleText.color
            font: TitleText.font
            wrapMode: Text.Wrap
        }

        // Which link: its title when it came with one, else the address.
        Label {
            Layout.fillWidth: true
            Layout.bottomMargin: 4
            text: FileNames.shown(root.title.length > 0 ? root.title : root.link.toString())
            color: SecondaryText.color
            font: SecondaryText.font
            elide: Text.ElideMiddle
            maximumLineCount: 1
        }

        DialogButton {
            objectName: "linkWatch"
            Layout.fillWidth: true
            kind: "primary"
            iconSource: "../icons/play.svg"
            text: qsTr("Watch")
            onClicked: {
                root.close()
                root.watchChosen(root.link, root.title)
            }
        }

        DialogButton {
            objectName: "linkDownload"
            Layout.fillWidth: true
            kind: "primary"
            iconSource: "../icons/download.svg"
            text: qsTr("Download")
            onClicked: {
                root.close()
                root.downloadChosen(root.link)
            }
        }

        DialogButton {
            objectName: "linkCancel"
            Layout.alignment: Qt.AlignRight
            text: qsTr("Cancel")
            onClicked: root.close()
        }
    }
}
