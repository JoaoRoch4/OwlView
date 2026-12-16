// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// The pulls from the window's edges (out of UiMain.qml since 2026-11-20, at
// the user's request): the file browser from the left, the playlist from
// the right, following the finger, in a 200 dp band in the middle of each
// side edge, the most Android keeps from its back gesture (SystemGestures;
// UiMain excludes the bands); the rest of the edges still go back. And a
// pull up from the bottom of the video brings the hidden controls back,
// above Android's home gesture, which owns the very bottom. It fills the
// window; only its bands take a touch.
Item {
    id: root

    required property SlidingPanel leftDrawer
    required property SlidingPanel rightDrawer
    // Something open over the player: no pull.
    property bool blocked: false
    // The controls hidden: the pull up brings them back.
    property bool controlsHidden: false

    // Each side band's height and width.
    readonly property real bandHeight: Math.min(200, height)
    readonly property real bandWidth: 24

    // A drawer begins to come out.
    signal opening()
    // The pull up from the bottom.
    signal pulledUp()

    EdgeDrag {
        x: 0
        y: (root.height - root.bandHeight) / 2
        width: root.bandWidth
        height: root.bandHeight
        enabled: !root.blocked
        drawer: root.leftDrawer
        fromLeft: true
        onOpening: root.opening()
    }
    EdgeDrag {
        x: root.width - root.bandWidth
        y: (root.height - root.bandHeight) / 2
        width: root.bandWidth
        height: root.bandHeight
        enabled: !root.blocked
        drawer: root.rightDrawer
        fromLeft: false
        onOpening: root.opening()
    }

    Item {
        objectName: "pullUpBand"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: root.bandWidth
        anchors.rightMargin: root.bandWidth
        anchors.bottomMargin: 24
        height: 64
        enabled: root.controlsHidden && !root.blocked

        DragHandler {
            target: null
            xAxis.enabled: false
            onActiveTranslationChanged: {
                if (active && activeTranslation.y < -24)
                    root.pulledUp()
            }
        }
    }
}
