// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// To the top and to the end of a long list, side by side in its bottom right
// corner (the user's AutorTodo: "botão para baixo e para o topo: um SVG como
// o PgDn do teclado, no canto inferior direito, e ao lado um botão de seta
// para cima"). There while the list scrolls and a moment after, so nothing
// covers the pictures of a list at rest; the list does the going. The
// one-column feed has its own (FeedNav).
Item {
    id: root

    required property Flickable view
    // What the glass blurs.
    property Item backdrop: null
    // Off for a list that has another way.
    property bool off: false
    // Under two screens, the finger is as quick.
    readonly property bool far: root.view.contentHeight > 2.5 * root.view.height
    readonly property bool wanted: !root.off && root.far && !Selection.active
                                   && (moment.running || top.pressed || end.pressed)

    signal toTop()
    signal toEnd()

    parent: root.view
    anchors.right: parent ? parent.right : undefined
    anchors.bottom: parent ? parent.bottom : undefined
    anchors.rightMargin: 8
    anchors.bottomMargin: 24
    implicitWidth: buttons.implicitWidth + 8
    implicitHeight: 48
    z: 5
    opacity: root.wanted ? 1 : 0
    visible: opacity > 0

    Behavior on opacity {
        NumberAnimation {
            duration: moment.anim.duration
            easing: moment.anim.enterCurve
        }
    }

    // A list placed by the app (a tab opened where it was) shows nothing:
    // only the finger's scrolls, and what follows them.
    Connections {
        target: root.view

        function onContentYChanged(): void {
            if (root.view.moving || moment.running)
                moment.restart()
        }
    }

    Timer {
        id: moment

        readonly property FadeAnim anim: FadeAnim {}

        interval: moment.anim.waitDuration
    }

    GlassSurface {
        anchors.fill: parent
        backdrop: root.backdrop
        draw: DrawBar {}
    }

    Row {
        id: buttons

        anchors.centerIn: parent

        CircleButton {
            id: end

            objectName: "scrollToEnd"
            source: "../icons/arrow-down-to-line.svg"
            Accessible.name: qsTr("To the end")
            onClicked: {
                moment.restart()
                root.toEnd()
            }
        }
        CircleButton {
            id: top

            objectName: "scrollToTop"
            source: "../icons/arrow-up-to-line.svg"
            Accessible.name: qsTr("To the top")
            onClicked: {
                moment.restart()
                root.toTop()
            }
        }
    }
}
