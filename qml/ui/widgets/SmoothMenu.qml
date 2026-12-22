// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// A Menu whose list scrolls with momentum when it is taller than the window
// (Config's flick values), as the app's other lists: the item menu, the sort
// menus. Drawn as its draw says (DrawMenu by default); otherwise Material's
// own Menu.
Menu {
    id: control

    // What kind of window it is: a menu (DrawMenu, the sort and view
    // menus), or a context menu's kind (DrawItemMenu, DrawVideoMenu).
    property DrawModal draw: DrawMenu {}
    // It lets go as it starts to close, not when it has faded: the tap after
    // a choice is for what is behind (DrawModal::letGo()).
    onAboutToShow: control.draw.open = true
    onAboutToHide: control.draw.letGo()

    // A menu takes every touch while it shows (DrawModal, as the dialogs):
    // one outside only closes it. The window behind isn't dimmed, so the
    // menu's shadow still reads against it.
    modal: !control.visible || control.draw.open
    dim: false

    // Every menu as the app's menu glass, over the window's content, not the
    // overlay it is in; Material's own width and row.
    background: GlassSurface {
        implicitWidth: 200
        implicitHeight: control.Material.menuItemHeight
        draw: control.draw
        still: control.opened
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
