// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// A drawer's view button, after Sort, with Lucide's icon for the view on
// show: a tap moves its list to the next view (TileLayout.nextMode: Masonry,
// Double row, List), a hold offers the three in a menu.
HeaderButton {
    id: control

    required property TileLayout layout

    source: control.iconFor(control.layout.mode)
    onClicked: control.layout.nextMode()
    onPressAndHold: {
        Haptics.longPress()
        views.popup()
    }

    function iconFor(mode: int): string {
        return mode === TileLayout.Double ? "icons/grid-2x2.svg"
             : mode === TileLayout.List ? "icons/list.svg"
                                        : "icons/square.svg"
    }

    SmoothMenu {
        id: views

        MenuItem {
            text: qsTr("Masonry")
            icon.source: control.iconFor(TileLayout.Masonry)
            checkable: true
            checked: control.layout.mode === TileLayout.Masonry
            onTriggered: control.layout.mode = TileLayout.Masonry
        }
        MenuItem {
            text: qsTr("Double row")
            icon.source: control.iconFor(TileLayout.Double)
            checkable: true
            checked: control.layout.mode === TileLayout.Double
            onTriggered: control.layout.mode = TileLayout.Double
        }
        MenuItem {
            text: qsTr("List")
            icon.source: control.iconFor(TileLayout.List)
            checkable: true
            checked: control.layout.mode === TileLayout.List
            onTriggered: control.layout.mode = TileLayout.List
        }
    }
}
