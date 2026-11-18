// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Layouts
import io.qt.filenameprovider

// The settings' Language section (SettingsPanel, under its title): the
// app's language, Preferences.language ("en" or "pt_BR"). AppTranslator
// (C++) switches the texts as soon as it changes, without a restart, and
// Android's "App languages" follows it. The options' names are each
// language's own, never translated. tests/tst_ui_translation taps it by its
// objectName.
ColumnLayout {
    id: root

    // Whether the options show (the panel keeps one choice open at a time).
    property bool open: false

    // The header tapped: the panel opens or closes the options.
    signal toggled()
    // A language picked: the panel closes the options.
    signal chosen()

    spacing: 2

    SettingsChoice {
        objectName: "languageChoice"
        Layout.fillWidth: true
        label: qsTr("Language")
        options: ["English", "Português (Brasil)"]
        current: Preferences.language === "pt_BR" ? 1 : 0
        open: root.open
        onToggled: root.toggled()
        onPicked: (index) => {
            Preferences.language = index === 1 ? "pt_BR" : "en"
            root.chosen()
        }
    }
}
