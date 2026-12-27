// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// The one view menu of every list (the user, 2026-12-15: "um menu universal
// de tipos de visualização"): the views its ViewModes offers, the one on
// show checked, and, with the masonry on show, its column count when the
// list offers one (the home screen: Auto, 1 to 4). What each list offers
// and where the choice goes is C++ (ViewModes); this only shows it.
SmoothMenu {
    id: menu

    required property ViewModes views

    Instantiator {
        model: menu.views.options

        delegate: MenuItem {
            id: entry

            required property viewOption modelData

            objectName: "view_" + entry.modelData.mode
            text: entry.modelData.name
            icon.source: Qt.resolvedUrl("../" + entry.modelData.icon)
            checkable: true
            checked: menu.views.mode === entry.modelData.mode
            onTriggered: menu.views.choose(entry.modelData.mode)
        }

        onObjectAdded: (index, object) => menu.insertItem(index, object as MenuItem)
        onObjectRemoved: (index, object) => menu.removeItem(object as MenuItem)
    }

    // The masonry's columns: Auto (as many as fit) or a count.
    Item {
        id: columnsRow

        objectName: "columnsRow"
        visible: menu.views.mode === TileLayout.Masonry && menu.views.columnChoices.length > 0
        width: menu.width
        height: columnsRow.visible ? combo.implicitHeight + 8 : 0

        Label {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Columns")
        }

        ComboBox {
            id: combo

            objectName: "columnsCombo"
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            width: 96
            model: menu.views.columnChoices
            currentIndex: menu.views.columnChoices.indexOf(menu.views.columns)
            displayText: combo.nameOf(menu.views.columns)
            onActivated: (index) => menu.views.chooseColumns(menu.views.columnChoices[index])

            function nameOf(count: int): string {
                return count === 0 ? qsTr("Auto") : String(count)
            }

            delegate: MenuItem {
                id: choice

                required property int modelData
                required property int index

                objectName: "columns_" + choice.modelData
                width: combo.width
                text: combo.nameOf(choice.modelData)
                highlighted: combo.highlightedIndex === choice.index
            }
        }
    }

    MenuSeparator {}

    // Not a view, but how all of them look: privacy mode, the pictures
    // blurred, the names as emoji and no sound (Settings → Appearance has
    // the same switch, "Privacy mode").
    MenuItem {
        objectName: "view_blur"
        // Short: the menu is as narrow as its views' names (the user,
        // 2026-12-27, chose "Privacidade").
        text: qsTr("Privacy")
        checkable: true
        checked: Preferences.blurThumbs
        onTriggered: Preferences.blurThumbs = !Preferences.blurThumbs
    }
}
