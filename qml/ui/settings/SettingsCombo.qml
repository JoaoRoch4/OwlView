// SPDX-License-Identifier: BSD-3-Clause
//
// A copy of owl-stl's src/external/qt/ui/controls/settings/SettingsCombo.qml
// (OWL_STL_COMMIT of cmake/owl.cmake), with the app's imports: a fix goes to
// both.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// A settings row with a combo box: its label, an optional line, and
// SmoothCombo at the right with the choice (the user, 2026-12-26: "Combo
// box"); a tap on the texts opens it too, as anywhere on the other rows. For
// short choices, a number or a word; SettingsChoice opens long
// ones under the row.
RowLayout {
    id: root

    property string label
    property string subtitle
    property list<string> options
    property int current: 0
    // SmoothCombo's: null over something drawn anew each frame.
    property Item backdrop: root.ApplicationWindow.contentItem

    signal picked(int index)

    spacing: 12

    ColumnLayout {
        Layout.fillWidth: true
        Layout.minimumHeight: 48
        Layout.leftMargin: 4
        Layout.topMargin: 4
        Layout.bottomMargin: 4
        spacing: 2

        TapHandler {
            enabled: combo.enabled
            onTapped: combo.popup.open()
        }

        Label {
            objectName: root.objectName + "-label"
            Layout.fillWidth: true
            text: root.label
            color: BodyText.color
            font: BodyText.font
            wrapMode: Text.Wrap
        }

        Label {
            Layout.fillWidth: true
            visible: root.subtitle !== ""
            text: root.subtitle
            color: CaptionText.color
            font: CaptionText.font
            lineHeight: 1.35
            wrapMode: Text.Wrap
        }
    }

    SmoothCombo {
        id: combo

        objectName: root.objectName + "-combo"
        Layout.rightMargin: 4
        Accessible.name: root.label
        backdrop: root.backdrop
        enabled: root.enabled && combo.count > 0
        model: root.options
        currentIndex: root.current
        // The owner decides: the combo shows what it says, not the tap, nor
        // the first option, where Qt goes when the list changes.
        onActivated: (index) => {
            root.picked(index)
            combo.follow()
        }
        onModelChanged: combo.follow()

        function follow(): void {
            combo.currentIndex = Qt.binding(() => root.current)
        }
    }
}
