// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// In place of the file browser's list while the folder on show can't be read
// (FileBrowser.hasAccess): why, and the button that opens it. The gallery's
// permissions or "All files access"; the app started again, for a USB drive
// whose access was only just given; no button when neither would do.
ColumnLayout {
    id: root

    // FileBrowser's properties of the same names.
    property bool needsRestart
    property bool driveRefused

    signal accessTapped()
    signal restartTapped()

    spacing: 16

    Item {
        Layout.fillHeight: true
    }

    Label {
        objectName: "fileAccessText"
        Layout.fillWidth: true
        text: {
            if (root.driveRefused)
                return qsTr("The access is given, but Android still keeps this drive closed to the app. Unplug it and plug it in again.")
            if (root.needsRestart)
                return qsTr("The access is given, but Android only opens a USB drive to an app that starts with it. Restart the app to open the drive.")
            return qsTr("To show your videos, music and pictures, the app needs permission to read them.")
        }
        color: NameText.color
        font: NameText.font
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
    }

    Button {
        objectName: "fileAccessButton"
        Layout.alignment: Qt.AlignHCenter
        visible: !root.driveRefused
        text: root.needsRestart ? qsTr("Restart the app") : qsTr("Allow access")
        highlighted: true
        onClicked: root.needsRestart ? root.restartTapped() : root.accessTapped()
    }

    Item {
        Layout.fillHeight: true
    }
}
