// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

// A Menu whose list scrolls with momentum when it is taller than the window
// (Config's flick values), as the app's other lists: the item menu, the sort
// menus. Otherwise Material's own Menu.
Menu {
    id: control

    contentItem: ListView {
        implicitHeight: contentHeight
        model: control.contentModel
        interactive: Window.window
                     ? contentHeight + control.topPadding + control.bottomPadding > control.height
                     : false
        clip: true
        currentIndex: control.currentIndex
        boundsBehavior: Flickable.DragAndOvershootBounds
        flickDeceleration: Config.flickDeceleration
        maximumFlickVelocity: Config.flickVelocity

        ScrollIndicator.vertical: ScrollIndicator {}
    }
}
