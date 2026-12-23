// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Shapes
import Config
import io.qt.filenameprovider

// The playback rate in the bar, "1.0x" and a chevron that turns while the
// speeds' menu is open (menuOpen; the menu is the player's, RateMenu, since
// 2026-12-23).
AbstractButton {
    id: root

    property bool menuOpen: false

    implicitWidth: content.implicitWidth + 16
    implicitHeight: 40

    background: Rectangle {
        radius: 6
        color: root.down || root.menuOpen ? Config.currentLineColor : "transparent"
    }

    contentItem: Item {
        Row {
            id: content

            anchors.centerIn: parent
            spacing: 6

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: root.text
                color: PictureText.color
                font: PictureText.font
            }

            // The app's chevron (icons/chevron-down.svg), drawn: the icons
            // are the Ui module's.
            Shape {
                id: chevron

                anchors.verticalCenter: parent.verticalCenter
                width: 10
                height: 6
                rotation: root.menuOpen ? turn.anim.turn : 0
                preferredRendererType: Shape.CurveRenderer

                Behavior on rotation {
                    NumberAnimation {
                        id: turn

                        readonly property IconAnim anim: IconAnim {}

                        duration: turn.anim.duration
                    }
                }

                ShapePath {
                    strokeWidth: 1.5
                    strokeColor: PictureText.color
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    joinStyle: ShapePath.RoundJoin
                    startX: 1
                    startY: 1

                    PathLine { x: 5; y: 5 }
                    PathLine { x: 9; y: 1 }
                }
            }
        }
    }
}
