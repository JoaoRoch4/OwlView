// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// A Menu whose list scrolls with momentum when it is taller than the window
// (Config's flick values), as the app's other lists: the item menu, the sort
// menus. Drawn as every menu is (DrawMenu); otherwise Material's own Menu.
Menu {
    id: control

    // Every menu as the app's menu glass (DrawMenu), over the window's
    // content, not the overlay it is in; Material's own width and row.
    background: GlassSurface {
        implicitWidth: 200
        implicitHeight: control.Material.menuItemHeight
        draw: DrawMenu {}
        backdrop: control.ApplicationWindow.contentItem
    }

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
