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
// this passes the fingers on.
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
                visible: !cube.broken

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
                    onTranslationChanged: (delta) => cube.turnBy(delta.x, delta.y)
                }

                PinchHandler {
                    target: null
                    onScaleChanged: (delta) => cube.pinchBy(delta, 0)
                    onRotationChanged: (delta) => cube.pinchBy(1, delta)
                    onTranslationChanged: (delta) => cube.turnBy(delta.x, delta.y)
                }
            }

            Label {
                objectName: "cubeBroken"
                anchors.centerIn: parent
                visible: cube.broken
                width: parent.width - 64
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: qsTr("This needs OpenGL ES 3")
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
                visible: !cube.broken && opacity > 0
                text: qsTr("Drag to turn, pinch to come closer")
                color: HintText.color
                font: HintText.font

                Behavior on opacity {
                    NumberAnimation {
                        id: hintFade

                        readonly property BarAnim anim: BarAnim {}

                        duration: hintFade.anim.durationFor(false)
                    }
                }
            }

            CircleButton {
                objectName: "cubeClose"
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: 8 + parent.SafeArea.margins.top
                anchors.rightMargin: 8 + parent.SafeArea.margins.right
                source: "../icons/x.svg"
                Accessible.name: qsTr("Close")
                onClicked: root.close()
            }
        }
    }
}
