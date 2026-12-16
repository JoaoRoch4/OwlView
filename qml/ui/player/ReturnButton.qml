// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// The way back after a video started at its thumbnail's scrub (the user's
// request of 2026-11-18, "salvando a posição aparecendo um botão de
// voltar"): the play icon turned backwards, shown a few seconds by show(),
// taking the video back to the position it had saved (returned).
AbstractButton {
    id: root

    // Where it goes back to, in ms.
    property real target: 0

    signal returned(real position)

    function show(position: real): void {
        root.target = position
        root.visible = true
        hideTimer.restart()
    }

    width: 56
    height: 56
    visible: false
    Accessible.name: qsTr("Back to %1").arg(TimeText.clock(root.target))
    onClicked: {
        root.visible = false
        root.returned(root.target)
    }

    background: null
    contentItem: Icon {
        objectName: "returnIcon"
        source: "../icons/play_back.svg"
        size: 56
        // Over the video: white in both themes.
        tint: "transparent"
    }

    Timer {
        id: hideTimer

        readonly property ReturnOfferAnim anim: ReturnOfferAnim {}

        interval: hideTimer.anim.waitDuration
        onTriggered: root.visible = false
    }
}
