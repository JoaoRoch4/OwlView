// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// A window of its own filling the screen, its pages behind tabs (the user's
// request of 2026-11-23: "faz a janela própria de configurações com abas";
// the design canvas's "Configurações" artboard): DrawScreen's glass over
// what is behind, lit from the top, the edge's glow along it; a header with
// ← and the title; the tabs (TextTabs over a Tabs); then the open tab's page,
// scrolling. The pages are its children, each visible while its tab is
// open. Another tab, or a tap on the one open, starts at the top.
Item {
    id: root

    required property Tabs tabs
    property string title
    // What lies behind, for the glass (UiMain: Home or the video).
    property Item backdrop: null
    // The pages, inside the scrolling column.
    default property alias pages: column.data
    // The page's room from the window's sides.
    property real sideMargin: 16
    // The page in view moved (a scroll, another tab).
    readonly property alias pageY: flick.contentY

    // ← in the header: Back's way out.
    signal backTapped()

    function toTop(): void {
        flick.contentY = flick.originY - flick.topMargin
    }

    DrawScreen {
        id: look
    }

    GlassSurface {
        anchors.fill: parent
        draw: look
        backdrop: root.backdrop
    }

    // Taps stay on the window, away from what is under it.
    MouseArea {
        anchors.fill: parent
    }

    Rectangle {
        width: parent.width
        height: look.glowWidth

        Glow {
            id: edgeGlow

            near: look.glowStart
            far: look.glowEnd
        }

        gradient: Gradient {
            orientation: Gradient.Horizontal

            // glowStart on the lamp's side (Glow, C++).
            GradientStop { position: 0; color: edgeGlow.leftColor }
            GradientStop { position: 1; color: edgeGlow.rightColor }
        }
    }

    Item {
        id: header

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: root.SafeArea.margins.top * Preferences.screenRoom
        anchors.leftMargin: root.SafeArea.margins.left * Preferences.screenRoom
        anchors.rightMargin: root.SafeArea.margins.right * Preferences.screenRoom
        height: 56

        HeaderButton {
            id: back

            objectName: "windowBack"
            anchors.left: parent.left
            anchors.leftMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            source: "icons/arrow-left.svg"
            Accessible.name: qsTr("Back")
            onClicked: root.backTapped()
        }

        Label {
            anchors.left: back.right
            anchors.leftMargin: 4
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: root.title
            color: Config.secondaryColor
            font.pixelSize: 18
            elide: Text.ElideRight
        }
    }

    TextTabs {
        id: bar

        objectName: "windowTabs"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        tabs: root.tabs
    }

    Flickable {
        id: flick

        objectName: "windowPage"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: bar.bottom
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.SafeArea.margins.bottom * Preferences.screenRoom
        anchors.leftMargin: root.SafeArea.margins.left * Preferences.screenRoom
        anchors.rightMargin: root.SafeArea.margins.right * Preferences.screenRoom
        topMargin: 12
        bottomMargin: 16
        clip: true
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.DragAndOvershootBounds
        flickDeceleration: Config.flickDeceleration
        maximumFlickVelocity: Config.flickVelocity

        Column {
            id: column

            x: root.sideMargin
            width: flick.width - 2 * root.sideMargin
        }
    }

    Connections {
        target: root.tabs

        function onCurrentChanged(): void {
            root.toTop()
        }

        function onReselected(key: string): void {
            root.toTop()
        }
    }
}
