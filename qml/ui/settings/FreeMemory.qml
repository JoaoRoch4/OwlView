// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import io.qt.filenameprovider

// The settings' memory button (SettingsPanel, in Files; the user's
// AutorTodo: "botão de limpar a memória no app"): what MemoryCare does when
// a drawer closes, now, and how much the app holds after.
ColumnLayout {
    id: root

    spacing: 2

    // What the last tap did; empty before one.
    property string outcome

    DialogButton {
        objectName: "freeMemory"
        Layout.leftMargin: 4
        text: qsTr("Free memory")
        kind: "primary"
        onClicked: MemoryCare.freeNow(root.Window.window)
    }

    Label {
        objectName: "freeMemoryNote"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        text: root.outcome !== "" ? root.outcome
                                  : qsTr("Gives back what the app no longer uses. It already does it by itself when a drawer closes and when you leave the app.")
        color: CaptionText.color
        font: CaptionText.font
        wrapMode: Text.Wrap
    }

    Connections {
        target: MemoryCare

        function onFreed(before: int, after: int): void {
            root.outcome = qsTr("The app holds %1 MB (it was %2 MB).").arg(after).arg(before)
        }
    }
}
