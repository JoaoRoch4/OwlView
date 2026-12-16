// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// A drawer's view button, after Sort, with Lucide's icon for the view on
// show: a tap moves its list to the next view (ViewModes.next: Masonry,
// Square, Double row, List), a hold offers them in the view menu.
HeaderButton {
    id: control

    required property TileLayout layout

    source: Qt.resolvedUrl("../" + control.layout.views.icon)
    onClicked: control.layout.views.next()
    onPressAndHold: {
        Haptics.longPress()
        views.popup()
    }

    ViewMenu {
        id: views

        objectName: "viewMenu"
        views: control.layout.views
    }
}
