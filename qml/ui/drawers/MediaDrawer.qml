// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.qt.filenameprovider

// A drawer of the app, what the playlist's (PlaylistInfo) and the file
// browser's (FileBrowserPanel) both are (the user's request of 2026-11-23:
// "faz as duas gavetas serem filhas da mesma classe garantindo
// consistência"): the frame, the glass, the header and how it hides are
// drawn here once; a drawer only gives its header's lines (headerItems) and
// its body (body).
//
// README §8: a shadow in portrait (away from the lamp since 2026-11-28,
// as every shadow, no longer toward the player); the drawer as frosted
// glass over Home or the video (the Vulkanic Ashes), deeper toward the
// bottom and away from the lamp (Shade), the edge's glow along
// its top: every value DrawPanel's and DrawBar's (C++). The header floats over the body as glass, its shadow
// under it (the user's request, 2026-11-20: "o cabeçalho das gavetas fica em
// cima não ocupando espaço com sombra", as Home's top line): the list runs
// under it and keeps headerRoom free at its top. A moment after the last
// touch it slides up and out, back with a pull at the list's top or a
// scroll up (IdleHide, which the body's list drives: headerHide).
SlidingPanel {
    id: root

    // Its own ground is the glass (GlassSurface), never a fill of its own.
    color: "transparent"

    // The side it comes from: the file browser's from the left, the
    // playlist's from the right (its slide; its shadow is the lamp's).
    property bool fromLeft: false
    readonly property bool landscape: parent ? parent.width > parent.height : false
    // The body's margin at each side: the masonry runs out over it, from one
    // edge of the screen to the other (the user, 2026-12-16: "faz as
    // imagens irem de uma ponta a outra ... sem barra na lateral").
    readonly property real sideMargin: look.sideMargin
    // Room on the header's right for the player's top corner buttons, when
    // they are over it.
    property real cornerRoom: 0
    property bool searchOpen: false
    // What lies behind the drawer, for its glass.
    property Item backdrop: null
    // Something else keeps the header (the file browser's other tabs).
    property bool headerKept: false
    // The body's top: 0 runs it under the header (its list keeps headerRoom
    // free), headerHeight puts it below.
    property real bodyTop: 0
    property alias headerHideAfter: headerHide.hideAfter
    // The camera's hole, over the header when the app has the whole screen
    // (no status bar above it): its buttons leave that place empty
    // (HeaderRow; the user, 2026-12-24: "O simbolo de download fica
    // exatamente em baixo da camera", "Não era pra descer, era só pra não ter
    // um ícone ali"). Counted from the header's lines, 4 dp clear each side.
    readonly property bool underCamera: root.SafeArea.margins.top > 0 && CameraHole.top.width > 0
    readonly property real cameraX: CameraHole.top.x - 4 - look.sideMargin
                                    - (root.fromLeft || !root.parent ? 0 : root.parent.width - root.width)
    readonly property real cameraWidth: root.underCamera ? CameraHole.top.width + 8 : 0
    readonly property real headerRoom: headerBar.height * headerHide.shown
    readonly property real headerHeight: headerBar.height
    // The header's lines (the drawer's buttons, its search).
    property alias headerItems: headerColumn.data
    // The drawer's body: its list, and what goes with it.
    property alias body: column.data
    // The header's coming and going, for the body's list to drive: a pull
    // down at its top reveal()s it, its scroll follow()s.
    property alias headerHide: headerHide
    // The finger holds something of the list (a frame on its way to another
    // place): the drawer doesn't follow it.
    property bool fingerBusy: false

    // What the drawer and its header look like (C++: every value is
    // there, this file only reads them).
    DrawPanel {
        id: look

        landscape: root.landscape
    }

    DrawBar {
        id: barLook
    }

    Component.onCompleted: CameraHole.refresh()

    // Taps on the panel stay on it, away from the video below.
    MouseArea {
        anchors.fill: root
        preventStealing: true
    }

    // Its glass and its shadow toward the player.
    GlassSurface {
        anchors.fill: root
        z: -1
        draw: look
        backdrop: root.backdrop
        shown: 1 - root.slideOut
    }

    Rectangle {
        anchors.bottom: root.bottom
        width: root.width
        height: root.height / 2
        gradient: Gradient {
            GradientStop {
                position: 0
                color: Qt.rgba(look.depthColor.r, look.depthColor.g, look.depthColor.b, 0)
            }
            GradientStop { position: 1; color: look.depthColor }
        }
    }

    EasedShade {
        anchors.fill: root
        from: 0
        to: look.shade
    }

    EdgeGlow {
        width: root.width
        draw: look
    }

    // The header goes a moment after the last touch (the user's request,
    // 2026-11-19) and comes back with a pull down at the list's top; shown
    // again each time the drawer opens.
    IdleHide {
        id: headerHide

        held: root.searchOpen || !root.open || root.headerKept
    }

    Connections {
        target: root

        function onOpenChanged(): void {
            if (root.open) {
                headerHide.wake()
                CameraHole.refresh()
            }
        }

        function onLandscapeChanged(): void {
            CameraHole.refresh()
        }
    }

    // Any finger on the drawer, for headerHide: on top of everything, a
    // passive grab only, so the taps below get it as before (the panel's
    // MouseArea would take it first from a handler on the panel itself).
    Item {
        anchors.fill: parent
        z: 100

        PointHandler {
            target: null
            onActiveChanged: headerHide.touching = active
        }

        // The finger pushes the drawer back out of its side, at its speed,
        // as EdgeDrag pulled it out (the user's AutorTodo: "gesto para a
        // esquerda fecha a playlist, e para a direita fecha os arquivos"):
        // let go past a third of the way, or with a flick, it closes, and a
        // flick the other way closes it too. A long threshold, so a list
        // scrolls and a held preview rubs first: each then keeps its finger.
        DragHandler {
            id: push

            objectName: "drawerPush"

            property real velocity: 0  // px/s outwards, kept for the release.

            target: null
            enabled: root.open && !root.fingerBusy
            yAxis.enabled: false
            dragThreshold: 24

            onActiveChanged: {
                if (active) {
                    push.velocity = 0
                    root.dragging = true
                    root.dragOpen = 1
                    return
                }
                const out = 1 - root.dragOpen
                root.dragging = false
                if (out > 0.35 || Math.abs(push.velocity) > 600)
                    root.open = false
                root.dragOpen = -1
            }
            onActiveTranslationChanged: {
                if (!active)
                    return
                const outwards = root.fromLeft ? -1 : 1
                push.velocity = centroid.velocity.x * outwards
                root.dragOpen = Math.max(0, Math.min(1, 1 - activeTranslation.x * outwards
                                                        / Math.max(1, root.width)))
            }
        }
    }

    ColumnLayout {
        id: column

        anchors.fill: root
        anchors.topMargin: root.bodyTop
        anchors.leftMargin: look.sideMargin
        anchors.rightMargin: look.sideMargin
        anchors.bottomMargin: look.bottomMargin
        spacing: barLook.spacing
    }

    Item {
        id: headerBar

        objectName: "drawerHeader"
        width: root.width
        height: headerColumn.implicitHeight + 2 * barLook.padding
        y: -height * (1 - headerHide.shown)
        visible: headerHide.shown > 0

        GlassSurface {
            anchors.fill: parent
            draw: barLook
            backdrop: column
            shown: headerHide.shown
        }

        ColumnLayout {
            id: headerColumn

            x: column.x
            y: barLook.padding
            width: column.width
            spacing: barLook.spacing
            opacity: headerHide.shown
        }

        BarShadow {
            anchors.top: parent.bottom
            width: parent.width
            shown: headerHide.shown
        }
    }
}
