// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The OpenGL ES demo (the user, 2026-12-24: "Cria uma demo dentro do app
// usando o GLS e o QML"): a cube over the whole window, turned by a finger,
// nearer or further by two, under falling confetti. Opened by a hold on
// where the technical info says OpenGL ES. CubeView (C++) moves and draws it;
// this passes the fingers on. Its light is a real place's, by day or by night
// (the user's HDRIs, 2026-12-25).
AppDialog {
    id: root

    objectName: "cubeWindow"
    padding: 0
    margins: 0
    width: root.Overlay.overlay ? root.Overlay.overlay.width : 0
    height: root.Overlay.overlay ? root.Overlay.overlay.height : 0

    // The cube's own ground covers the window: no glass under it.
    background: Rectangle {
        color: Config.mainColor
    }

    // Only while it shows: closed, it takes no memory and no GPU.
    Loader {
        objectName: "cubeLoader"
        anchors.fill: parent
        active: root.visible
        sourceComponent: scene
    }

    Component {
        id: scene

        Item {
            CubeView {
                id: cube

                objectName: "cubeView"
                anchors.fill: parent
                Accessible.role: Accessible.Graphic
                Accessible.name: cube.glass ? qsTr("A glass cube under falling confetti")
                                            : qsTr("A stone cube under falling confetti")

                // Time goes by while the app is on the screen.
                FrameAnimation {
                    running: cube.drawn && cube.ready
                             && Application.state !== Qt.ApplicationHidden
                             && Application.state !== Qt.ApplicationSuspended
                    onTriggered: cube.advance(frameTime)
                }

                // The first finger stops the cube, before it moves.
                PointHandler {
                    onActiveChanged: {
                        if (active) {
                            hint.opacity = 0
                            cube.grab()
                        } else {
                            cube.letGo()
                        }
                    }
                }

                DragHandler {
                    target: null
                    maximumPointCount: 1
                    dragThreshold: 2
                    onTranslationChanged: function(delta: vector2d) { cube.turnBy(delta.x, delta.y) }
                }

                PinchHandler {
                    target: null
                    onScaleChanged: function(delta: real) { cube.pinchBy(delta, 0) }
                    onRotationChanged: function(delta: real) { cube.pinchBy(1, delta) }
                    onTranslationChanged: function(delta: vector2d) { cube.turnBy(delta.x, delta.y) }
                }
            }

            Label {
                objectName: "cubeBroken"
                anchors.centerIn: parent
                visible: root.opened && !cube.drawn
                width: parent.width - 64
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: qsTr("This needs OpenGL ES 3.2")
                color: HintText.color
                font: HintText.font
            }

            // Until the first touch.
            Label {
                id: hint

                objectName: "cubeHint"
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 32 + parent.SafeArea.margins.bottom
                visible: cube.drawn && opacity > 0
                text: qsTr("Drag to turn, pinch to come closer")
                // Over a bright place too.
                color: "white"
                font: HintText.font
                style: Text.Raised
                styleColor: "#80121212"

                Behavior on opacity {
                    NumberAnimation {
                        id: hintFade

                        readonly property BarAnim anim: BarAnim {}

                        duration: hintFade.anim.durationFor(false)
                    }
                }
            }

            // The other place: by day or by night.
            CircleButton {
                objectName: "cubePlace"
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.topMargin: 8 + parent.SafeArea.margins.top
                anchors.leftMargin: 8 + parent.SafeArea.margins.left
                visible: cube.drawn
                source: cube.night ? "../icons/sun.svg" : "../icons/moon.svg"
                tint: "white"
                Accessible.name: cube.night ? qsTr("Day") : qsTr("Night")
                onClicked: cube.night = !cube.night
            }

            // The other material: glass or stone.
            CircleButton {
                objectName: "cubeMaterial"
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.topMargin: 8 + parent.SafeArea.margins.top
                anchors.leftMargin: 56 + parent.SafeArea.margins.left
                visible: cube.drawn
                source: cube.glass ? "../icons/cube.svg" : "../icons/diamond.svg"
                tint: "white"
                Accessible.name: cube.glass ? qsTr("Stone") : qsTr("Glass")
                onClicked: cube.glass = !cube.glass
            }

            CircleButton {
                objectName: "cubeClose"
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: 8 + parent.SafeArea.margins.top
                anchors.rightMargin: 8 + parent.SafeArea.margins.right
                source: "../icons/x.svg"
                tint: "white"
                Accessible.name: qsTr("Close")
                onClicked: root.close()
            }
        }
    }
}
