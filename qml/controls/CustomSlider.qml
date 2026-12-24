// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import Config

// The app's slider: a thick track filled up to the value and a round handle,
// sized for a finger (the demo's track was 8 px high, with no handle).
// Horizontal, or vertical, filled from the bottom.
Slider {
    id: slider

    // Over the video (the seek bar): its handle white in both
    // themes; elsewhere (Settings) the theme's ink. Not "onPlayer": a
    // name of on and a capital is a signal handler's.
    property bool overVideo: true
    property alias backgroundColor: track.color
    property alias backgroundOpacity: track.opacity
    readonly property real thickness: 10
    // The filled part, from its start to the handle: one tone, unless the
    // owner gives more (the seek bar's blue and purple).
    property color fillStart: Config.highlightColor
    property color fillMiddle: slider.fillStart
    property color fillEnd: slider.fillStart
    // How far what it shows came (a video from the web), 0 to 1: a paler part
    // under the filled one (the user, 2026-12-24).
    property real reach: 0
    // The filled part shines around it, in its own colours (the theme Vice
    // City; a horizontal slider's).
    property bool neon: false

    component Shine: RectangularShadow {
        height: 10
        radius: 5
        blur: 16
    }

    padding: 6

    background: Item {
        x: slider.leftPadding
        y: slider.topPadding
        implicitWidth: slider.horizontal ? 120 : 36
        implicitHeight: slider.horizontal ? 36 : 120
        width: slider.availableWidth
        height: slider.availableHeight

        Rectangle {
            id: track

            anchors.centerIn: parent
            width: slider.horizontal ? parent.width : slider.thickness
            height: slider.horizontal ? slider.thickness : parent.height
            radius: slider.thickness / 2
            color: Config.highlightColor
            opacity: 0.25
        }

        Rectangle {
            objectName: "reach"
            visible: slider.reach > 0 && slider.horizontal
            x: track.x
            y: track.y
            width: track.width * Math.min(1, slider.reach)
            height: track.height
            radius: track.radius
            color: track.color
            opacity: 0.35
        }

        // Its shine: the start's, the middle's and the end's, one into the next.
        Item {
            id: shine

            objectName: "shine"
            visible: slider.neon && slider.horizontal
            x: filled.x
            y: filled.y
            width: filled.width
            height: filled.height

            Shine {
                width: shine.width / 3
                color: Qt.alpha(slider.fillStart, 0.7)
            }
            Shine {
                x: shine.width / 3
                width: shine.width / 3
                color: Qt.alpha(slider.fillMiddle, 0.7)
            }
            Shine {
                x: shine.width * 2 / 3
                width: shine.width / 3
                color: Qt.alpha(slider.fillEnd, 0.7)
            }
        }

        // The part up to the value. visualPosition already runs from the top
        // for a vertical slider.
        Rectangle {
            id: filled

            objectName: "filled"
            x: track.x
            y: slider.horizontal ? track.y : track.y + track.height * slider.visualPosition
            width: slider.horizontal ? track.width * slider.visualPosition : track.width
            height: slider.horizontal ? track.height : track.height * (1 - slider.visualPosition)
            radius: slider.thickness / 2
            gradient: Gradient {
                orientation: slider.horizontal ? Gradient.Horizontal : Gradient.Vertical

                GradientStop {
                    position: 0
                    color: slider.horizontal ? slider.fillStart : slider.fillEnd
                }
                GradientStop { position: 0.5; color: slider.fillMiddle }
                GradientStop {
                    position: 1
                    color: slider.horizontal ? slider.fillEnd : slider.fillStart
                }
            }
        }
    }

    handle: Rectangle {
        x: slider.leftPadding + (slider.horizontal
                                 ? slider.visualPosition * (slider.availableWidth - width)
                                 : (slider.availableWidth - width) / 2)
        y: slider.topPadding + (slider.horizontal
                                ? (slider.availableHeight - height) / 2
                                : slider.visualPosition * (slider.availableHeight - height))
        implicitWidth: 20
        implicitHeight: 20
        radius: 10
        color: slider.overVideo ? "white" : Config.secondaryColor
        visible: slider.enabled
    }
}
