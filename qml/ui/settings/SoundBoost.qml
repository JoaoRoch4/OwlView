// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import MediaControls
import io.qt.filenameprovider

// Settings → Playback: how much louder than the file the player plays (the
// user, 2026-12-23: "uma barrinha de amplificação nas configurações"),
// Preferences.soundBoost, heard at once. The phone's volume stays Android's.
ColumnLayout {
    id: root

    spacing: 2

    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        Layout.topMargin: 8

        Label {
            Layout.fillWidth: true
            text: qsTr("Sound boost")
            color: BodyText.color
            font: BodyText.font
        }

        Label {
            objectName: "soundBoostValue"
            text: slider.value > 0 ? qsTr("+%1 dB").arg(slider.value) : qsTr("Off")
            color: DetailText.color
            font: DetailText.font
        }
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        text: qsTr("Louder than the video itself, without distorting. High up, loud and quiet parts get closer.")
        color: CaptionText.color
        font: CaptionText.font
        lineHeight: 1.35
        wrapMode: Text.Wrap
    }

    CustomSlider {
        id: slider

        objectName: "soundBoostSlider"
        overVideo: false
        Layout.fillWidth: true
        from: 0
        to: 12
        stepSize: 1
        snapMode: Slider.SnapAlways
        value: Preferences.soundBoost
        onMoved: Preferences.soundBoost = slider.value
    }
}
