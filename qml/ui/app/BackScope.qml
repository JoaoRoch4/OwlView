// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material

// Android's Back for what it holds (UiMain). Since Qt 6.12 a Back that no
// item accepts sends the app to the background (moveTaskToBack in the
// Android plugin's keyUp) and the window's closing never comes, so Main.qml's
// onClosing, which used to route it, never ran: Back always left the app
// (the user's report of 2026-11-23, "voltar sempre sai do app"). Keys only
// reach the item with active focus and its parents, and nothing in the app
// asked for focus: this scope keeps it, takes Back on the press when
// canGoBack, and leaves it to Qt otherwise, which is the app going away from
// Home. A popup with focus (a menu, a dialog) gets Back first and closes.
FocusScope {
    id: root

    // Something to go back to (an open drawer, the player, a folder…).
    property bool canGoBack: false

    // Back taken: go back one step.
    signal goBack()

    focus: true

    Keys.onBackPressed: (event) => {
        event.accepted = root.canGoBack
        if (root.canGoBack)
            root.goBack()
    }

    // Whether the key events of item reach this scope or a popup: within
    // either, it is fine where it is.
    function holds(item: Item): bool {
        for (let at = item; at; at = at.parent) {
            if (at === root || at === root.Overlay.overlay)
                return true
        }
        return false
    }

    // Focus back here when it went nowhere (a closed popup, a field gone),
    // or Back would reach no item. Not while the window is in the
    // background, which has no focus at all.
    function keepFocus(): void {
        const window = root.Window.window
        if (window && window.active && !root.holds(root.Window.activeFocusItem))
            root.forceActiveFocus()
    }

    Connections {
        target: root.Window.window

        function onActiveFocusItemChanged(): void {
            Qt.callLater(root.keepFocus)
        }
        function onActiveChanged(): void {
            Qt.callLater(root.keepFocus)
        }
    }
}
