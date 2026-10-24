// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects

// A short message at the bottom of a panel (README §9, §12): 12 dp in from
// its sides, 20 above its bottom, dark and round, for 2.6 to 3.2 s by its
// length. Taps go through it.
Item {
    id: root

    function show(text: string) {
        label.text = text
        // About 2.6 s for a few words, up to 3.2 s for a long line.
        timer.interval = Math.min(3200, Math.max(2600, 2000 + text.length * 25))
        root.visible = true
        timer.restart()
    }

    anchors.left: parent ? parent.left : undefined
    anchors.right: parent ? parent.right : undefined
    anchors.bottom: parent ? parent.bottom : undefined
    anchors.leftMargin: 12
    anchors.rightMargin: 12
    anchors.bottomMargin: 20
    height: label.implicitHeight + 20
    visible: false

    RectangularShadow {
        anchors.fill: card
        offset.y: 6
        blur: 20
        radius: card.radius
        color: Qt.rgba(0, 0, 0, 0.5)
    }

    Rectangle {
        id: card

        anchors.fill: parent
        radius: 8
        color: Qt.rgba(0, 0, 0, 0.8)

        Label {
            id: label

            anchors.fill: parent
            leftPadding: 14
            rightPadding: 14
            topPadding: 10
            bottomPadding: 10
            color: "white"
            font.pixelSize: 14
            lineHeight: 1.35
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    Timer {
        id: timer

        onTriggered: root.visible = false
    }
}
