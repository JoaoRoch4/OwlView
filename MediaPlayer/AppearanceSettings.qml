// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import MediaControls
import io.qt.filenameprovider

// Settings → Appearance (the user's request, 2026-11-20): the Vulkanic
// Ashes glass on the rail, Home's top line and the drawers, and the blur of
// what is behind it (GlassSurface). The blur costs the GPU a pass a frame,
// so it has a switch of its own; with the glass off it is off and out of
// reach, its own choice kept for when the glass comes back. How much shows
// through the glass is a slider, the same for every panel (2026-11-23).
ColumnLayout {
    id: root

    spacing: 2

    // One of the themes, chosen with a tap; the one in use filled.
    component ThemeChoice: AbstractButton {
        id: choice

        property int theme: Preferences.Dark
        readonly property bool chosen: Preferences.theme === choice.theme

        Layout.fillWidth: true
        implicitHeight: 40
        Accessible.role: Accessible.RadioButton
        Accessible.name: choice.text
        Accessible.checked: choice.chosen
        onClicked: Preferences.theme = choice.theme

        background: Rectangle {
            radius: 6
            color: choice.chosen ? Colors.activeColor
                 : choice.down ? Colors.pressedColor : "transparent"
            border.width: 1
            // ash-500: the palette's hairlines and borders.
            border.color: choice.chosen ? Colors.activeColor : Colors.ash500
        }

        contentItem: Label {
            text: choice.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: Colors.secondaryColor
            font.pixelSize: 14
            elide: Text.ElideRight
        }
    }

    // The theme (Colors): the dark half, the light one, or the system's (the
    // user's request of 2026-11-23: "cria um modo claro").
    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        Layout.bottomMargin: 8
        spacing: 8

        Label {
            text: qsTr("Theme")
            color: Config.secondaryColor
            font.pixelSize: 15
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            ThemeChoice {
                objectName: "themeDark"
                theme: Preferences.Dark
                text: qsTr("Dark")
            }

            ThemeChoice {
                objectName: "themeLight"
                theme: Preferences.Light
                text: qsTr("Light")
            }

            ThemeChoice {
                objectName: "themeSystem"
                theme: Preferences.System
                text: qsTr("As the system")
            }
        }
    }

    SettingsToggle {
        objectName: "immersiveToggle"
        Layout.fillWidth: true
        label: qsTr("Full screen")
        subtitle: qsTr("The whole app on the whole screen: the system bars hidden (a swipe from the edge brings them back) and the camera's cutout used.")
        on: Preferences.immersive
        onFlipped: Preferences.immersive = !Preferences.immersive
    }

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

    // How much of what is behind shows through every glass panel.
    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        Layout.topMargin: 6
        enabled: Preferences.glass
        opacity: enabled ? 1 : 0.38
        spacing: 2

        RowLayout {
            Layout.fillWidth: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Glass transparency")
                color: Config.secondaryColor
                font.pixelSize: 15
            }

            Label {
                text: qsTr("%1 %").arg(Math.round(slider.value * 100))
                color: Config.secondaryTextColor
                font.pixelSize: 13
            }
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("How much of what is behind shows through the panels, the same for all of them.")
            color: Config.secondaryTextColor
            font.pixelSize: 12
            lineHeight: 1.35
            wrapMode: Text.Wrap
        }

        CustomSlider {
            id: slider

            objectName: "glassSlider"
            overVideo: false
            Layout.fillWidth: true
            from: 0
            to: 0.8
            stepSize: 0.05
            snapMode: Slider.SnapAlways
            value: Preferences.glassTransparency
            onMoved: Preferences.glassTransparency = slider.value
        }
    }
}
