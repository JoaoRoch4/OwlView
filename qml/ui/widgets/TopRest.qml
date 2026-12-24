// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// A list resting at its top stays at its top as a header floating over it
// (its topMargin) comes, grows or goes. A Flickable keeps contentY when its
// margin grows, so the header covered the list's first row:
// - a drawer placed at the top before its header was measured (2026-11-23,
//   tst_ui_drawer: contentY 0 under a topMargin of 84);
// - Home as it opened, "Continue watching" under the top line: a Flickable
//   goes to its top by itself only if nothing set contentY first, and its
//   ScrollBar does (the user, 2026-12-24: "Corrige o título escondido na
//   Home");
// - Home's top line, gone after a second, as it came back.
QtObject {
    id: root

    required property Flickable view
    // Followed by a binding, not a Connections, which would miss the
    // margin's first value.
    readonly property real margin: root.view.topMargin
    property real lastMargin: 0
    // The header came with a finger on the list, at its top (a pull down):
    // the list goes there once let go. A short pull ended half under it.
    property bool owed: false

    onMarginChanged: {
        const view = root.view
        if (view.contentY <= view.originY - root.lastMargin + 0.5) {
            if (view.moving)
                root.owed = true
            else
                view.contentY = view.originY - root.margin
        }
        root.lastMargin = root.margin
    }

    readonly property ScrollTop glide: ScrollTop {
        view: root.view
    }

    readonly property Connections watch: Connections {
        target: root.view

        function onMovementEnded(): void {
            const view = root.view
            // Not a list scrolled down meanwhile, nor one already there.
            if (root.owed && view.contentY < view.originY
                    && view.contentY > view.originY - root.margin)
                root.glide.run()
            root.owed = false
        }
    }
}
