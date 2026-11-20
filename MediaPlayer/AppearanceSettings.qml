// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Layouts
import io.qt.filenameprovider

// Settings → Appearance (the user's request, 2026-11-20): the Vulkanic
// Ashes glass on the rail, Home's top line and the drawers, and the blur of
// what is behind it (GlassSurface). The blur costs the GPU a pass a frame,
// so it has a switch of its own; with the glass off it is off and out of
// reach, its own choice kept for when the glass comes back.
ColumnLayout {
    id: root

    spacing: 2

    SettingsToggle {
        objectName: "glassToggle"
        Layout.fillWidth: true
        label: qsTr("Glass panels")
        subtitle: qsTr("The rail, the top line and the drawers look like frosted glass.")
        on: Preferences.glass
        onFlipped: Preferences.glass = !Preferences.glass
    }

    SettingsToggle {
        objectName: "blurToggle"
        Layout.fillWidth: true
        enabled: Preferences.glass
        opacity: enabled ? 1 : 0.38
        label: qsTr("Blur behind the glass")
        subtitle: qsTr("What is under a panel shows blurred. Uses more battery.")
        on: Preferences.glass && Preferences.glassBlur
        onFlipped: Preferences.glassBlur = !Preferences.glassBlur
    }
}
