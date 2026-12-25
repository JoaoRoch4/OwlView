// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Layouts
import io.qt.filenameprovider

// Settings → Credits (Credits, C++): everyone whose work is in the app,
// and the author's notice at the end. Its lines are made only while the
// tab shows: there is one for each library.
ColumnLayout {
    id: root

    readonly property list<credit> none: []

    spacing: 4

    CreditGroup {
        Layout.fillWidth: true
        name: "app"
        title: qsTr("The app")
        credits: root.visible ? Credits.app : root.none
    }

    CreditGroup {
        Layout.fillWidth: true
        name: "icons"
        title: qsTr("Icons")
        credits: root.visible ? Credits.icons : root.none
    }

    CreditGroup {
        Layout.fillWidth: true
        name: "pictures"
        title: qsTr("Pictures")
        credits: root.visible ? Credits.pictures : root.none
    }

    CreditGroup {
        Layout.fillWidth: true
        name: "sounds"
        title: qsTr("Sounds")
        credits: root.visible ? Credits.sounds : root.none
    }

    CreditGroup {
        Layout.fillWidth: true
        name: "programs"
        title: qsTr("Programs")
        credits: root.visible ? Credits.programs : root.none
    }

    CreditGroup {
        Layout.fillWidth: true
        name: "libraries"
        title: qsTr("Libraries")
        credits: root.visible ? Credits.libraries : root.none
    }

    CreditGroup {
        Layout.fillWidth: true
        name: "owners"
        title: qsTr("Tools, languages and trademarks")
        credits: root.visible ? Credits.owners : root.none
    }

    DrawnText {
        objectName: "creditsOwners"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        look: DetailText
        text: qsTr("Each name and trademark belongs to its owner. None of them made this app or endorses it.")
        wrapMode: Text.Wrap
    }

    // The author's own notice (the user, 2026-12-23).
    DrawnText {
        objectName: "creditsAi"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        Layout.topMargin: 20
        Layout.bottomMargin: 8
        look: DetailText
        text: qsTr("This app was developed with the help of AI. However, all of its content was reviewed and supervised by the author. Any error the AI may have caused is the author's responsibility.")
        wrapMode: Text.Wrap
    }
}
