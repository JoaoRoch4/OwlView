// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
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
            color: SmallText.color
            font: SmallText.font
            elide: Text.ElideRight
        }
    }

    // The theme (Colors): the dark half, the light one, the dark one in neon
    // or in greys, or the system's (the user's requests of 2026-11-23, "cria
    // um modo claro", and 2026-12-23).
    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        Layout.bottomMargin: 8
        spacing: 8

        Label {
            text: qsTr("Theme")
            color: BodyText.color
            font: BodyText.font
        }

        // Two a row on the phone upright, the last alone; all in one row where
        // they fit.
        GridLayout {
            id: themes

            Layout.fillWidth: true
            columns: root.width >= 560 ? 5 : 2
            uniformCellWidths: true
            columnSpacing: 6
            rowSpacing: 6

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

            // The dark one in neon (the user, 2026-12-23: "Deixa como um
            // tema").
            ThemeChoice {
                objectName: "themeViceCity"
                theme: Preferences.ViceCity
                text: qsTr("Vice City")
            }

            // No colour at all (the user, 2026-12-23: "tambem um tema
            // monocromatico preto e branco e cinza").
            ThemeChoice {
                objectName: "themeMonochrome"
                theme: Preferences.Monochrome
                text: qsTr("Monochrome")
            }

            ThemeChoice {
                objectName: "themeSystem"
                Layout.columnSpan: themes.columns === 2 ? 2 : 1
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

    // AutorTodo: "scrollbar opcional".
    SettingsToggle {
        objectName: "scrollBarToggle"
        Layout.fillWidth: true
        label: qsTr("Scroll bar")
        subtitle: qsTr("A bar at the right of the lists, to drag them far at once.")
        on: Preferences.scrollBar
        onFlipped: Preferences.scrollBar = !Preferences.scrollBar
    }

    // What `blur on` does (Preferences::blurThumbs; the user, 2026-12-26:
    // "Faz um togle logo no menu"); the lists' view menu has it too. Its
    // name since 2026-12-27 (the user: "renomeia o slider para modo
    // privacidade"), when it also took the app's sound away ("não pode ter
    // áudio nesse modo").
    SettingsToggle {
        objectName: "blurThumbsToggle"
        Layout.fillWidth: true
        label: qsTr("Privacy mode")
        subtitle: qsTr("The thumbnails, the player and its previews show blurred, the file names as emoji, and the app makes no sound, to record or show the screen. Switching it off asks for your fingerprint or PIN.")
        on: Preferences.blurThumbs
        onFlipped: Preferences.blurThumbs = !Preferences.blurThumbs
    }

    // The buttons' click and the navigation's sounds (UiSounds; the user,
    // 2026-12-23).
    SettingsToggle {
        objectName: "soundsToggle"
        Layout.fillWidth: true
        label: qsTr("Sounds")
        subtitle: qsTr("A click on the buttons, and a short sound when a folder, a drawer or the player opens or closes.")
        on: Preferences.uiSounds
        onFlipped: Preferences.uiSounds = !Preferences.uiSounds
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
        opacity: Preferences.glass ? 1 : 0.38
        label: qsTr("Blur behind the glass")
        subtitle: qsTr("What is under a panel shows blurred. Uses more battery.")
        on: Preferences.glass && Preferences.glassBlur
        onFlipped: Preferences.glassBlur = !Preferences.glassBlur
    }

    // The lamp's light on the glass (the user, 2026-12-20: "Cria um toggle
    // para desligar esse efeito de iluminação também").
    SettingsToggle {
        objectName: "lightToggle"
        Layout.fillWidth: true
        enabled: Preferences.glass
        opacity: Preferences.glass ? 1 : 0.38
        label: qsTr("Light on the glass")
        subtitle: qsTr("The lamp's light, the sheen and the lit edges on every panel.")
        on: Preferences.glass && Preferences.glassLight
        onFlipped: Preferences.glassLight = !Preferences.glassLight
    }

    // How much of what is behind shows through every glass panel.
    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        Layout.topMargin: 6
        enabled: Preferences.glass
        opacity: Preferences.glass ? 1 : 0.38
        spacing: 2

        RowLayout {
            Layout.fillWidth: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Glass transparency")
                color: BodyText.color
                font: BodyText.font
            }

            Label {
                text: qsTr("%1 %").arg(Math.round(slider.value * 100))
                color: DetailText.color
                font: DetailText.font
            }
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("How much of what is behind shows through the panels, the same for all of them.")
            color: CaptionText.color
            font: CaptionText.font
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
