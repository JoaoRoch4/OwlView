// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// A short message at the bottom of a panel (README §9, §12): 12 dp in from
// its sides, 20 above its bottom, dark and round, for 2.6 to 3.2 s by its
// length (ToastAnim). Taps go through it.
Item {
    id: root

    // Its shadow (ShadowToast: how high, C++).
    readonly property ShadowToast cast: ShadowToast {}

    function show(text: string) {
        label.text = text
        // Longer for a longer line (ToastAnim).
        timer.interval = timer.anim.waitFor(text.length)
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

    ShadowCast {
        anchors.fill: card
        radius: card.radius
        draw: root.cast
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
            color: ToastText.color
            font: ToastText.font
            lineHeight: 1.35
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    Timer {
        id: timer

        readonly property ToastAnim anim: ToastAnim {}

        onTriggered: root.visible = false
    }
}
