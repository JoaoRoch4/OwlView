// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.qt.filenameprovider

// The settings' Permissions rows (SettingsPanel): one per access of
// AppAccess, on when Android grants it. A tap asks for it, in the app or on
// its Settings screen (read again on return). tests/tst_ui_accesssettings
// taps them by their objectNames.
ColumnLayout {
    id: root

    required property AppAccess access

    spacing: 2

    // Android is asked only while this page is up.
    Binding {
        target: root.access
        property: "watched"
        value: root.visible
    }

    Repeater {
        model: root.access.items

        delegate: SettingsToggle {
            required property accessItem modelData

            Layout.fillWidth: true
            objectName: "access-" + modelData.key
            label: modelData.title
            subtitle: modelData.detail
            on: modelData.granted
            onFlipped: root.access.request(modelData.key)
        }
    }
}
