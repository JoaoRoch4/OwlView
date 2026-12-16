// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

// The app's slider: a thick track filled up to the value and a round handle,
// sized for a finger (the demo's track was 8 px high, with no handle).
// Horizontal, or vertical (the volume's popup), filled from the bottom.
Slider {
    id: slider

    // Over the video (the seek bar, the volume): its handle white in both
    // themes; elsewhere (Settings) the theme's ink. Not "onPlayer": a
    // name of on and a capital is a signal handler's.
    property bool overVideo: true
    property alias backgroundColor: track.color
    property alias backgroundOpacity: track.opacity
    readonly property real thickness: 10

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

        // The part up to the value. visualPosition already runs from the top
        // for a vertical slider.
        Rectangle {
            x: track.x
            y: slider.horizontal ? track.y : track.y + track.height * slider.visualPosition
            width: slider.horizontal ? track.width * slider.visualPosition : track.width
            height: slider.horizontal ? track.height : track.height * (1 - slider.visualPosition)
            radius: slider.thickness / 2
            color: Config.highlightColor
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
