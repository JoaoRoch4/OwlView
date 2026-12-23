// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import MediaControls

// The player's top corner (README §1), right to left: the X, the gear (the
// settings) and the info card. Split out of Main.qml on 2026-11-20, at the
// user's request; Main.qml places it, fades it and opens what is tapped.
Row {
    id: root

    // The settings or the info card on show: its button lit.
    property bool settingsOn: false
    property bool infoOn: false

    signal closeTapped()
    signal settingsTapped()
    signal infoTapped()

    layoutDirection: Qt.RightToLeft
    spacing: 4

    CircleButton {
        objectName: "cornerClose"
        source: "../icons/x.svg"
        iconSize: 24
        // Over the player, dark in both themes: the SVGs' white.
        tint: "transparent"
        Accessible.name: qsTr("Close the video")
        onClicked: root.closeTapped()
    }

    CircleButton {
        objectName: "cornerSettings"
        source: "../icons/settings.svg"
        tint: "transparent"
        active: root.settingsOn
        Accessible.name: qsTr("Settings")
        onClicked: root.settingsTapped()
    }

    CircleButton {
        objectName: "cornerInfo"
        source: ControlImages.plainIconSource("Info_Icon")
        tint: "transparent"
        active: root.infoOn
        Accessible.name: qsTr("Info")
        onClicked: root.infoTapped()
    }
}
