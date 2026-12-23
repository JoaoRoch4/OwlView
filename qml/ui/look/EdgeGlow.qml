// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Effects
import io.qt.filenameprovider

// The glow along a window's top (gradient-edge: its colours and how thick
// are its kind's, C++), over the window's own layers: the drawers', the
// settings', the player's bar. In Vice City it shines around it too.
Item {
    id: root

    required property DrawWindows draw
    // Its start on the lamp's side; off, on the left (the player's bar, as
    // its progress).
    property bool fromLamp: true

    height: root.draw.glowWidth

    Glow {
        id: ends

        near: root.draw.glowStart
        far: root.draw.glowEnd
    }

    RectangularShadow {
        objectName: "edgeNeon"
        anchors.fill: line
        visible: Colors.neon
        blur: 14
        spread: 1
        color: Qt.alpha(root.draw.glowMiddle, 0.6)
    }

    Rectangle {
        id: line

        objectName: "edgeLine"
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal

            GradientStop {
                position: 0
                color: root.fromLamp ? ends.leftColor : root.draw.glowStart
            }
            GradientStop { position: 0.5; color: root.draw.glowMiddle }
            GradientStop {
                position: 1
                color: root.fromLamp ? ends.rightColor : root.draw.glowEnd
            }
        }
    }
}
