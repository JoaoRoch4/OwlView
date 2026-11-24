// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// Back to the start (out of UiMain.qml since 2026-11-20, at the user's
// request): offered for a while (RestartOfferAnim) when an entry that resumed where it was left
// starts playing (offer()), gone at a tap. UiMain places it over the video
// and rewinds the player (restartTapped).
RoundButton {
    id: root

    signal restartTapped()

    // Shown for RestartOfferAnim's wait.
    function offer(): void {
        root.visible = true
        hideTimer.restart()
    }

    width: 64
    height: 64
    visible: false
    // Material's insets and padding would shrink the circle.
    padding: 0
    topInset: 0
    bottomInset: 0
    leftInset: 0
    rightInset: 0
    text: "<<"
    font.pixelSize: 22
    font.bold: true
    Material.foreground: "white"
    // The depth's color, never pure black (the user's rule).
    background: Rectangle {
        radius: width / 2
        color: Qt.rgba(Config.playerColor.r, Config.playerColor.g, Config.playerColor.b, 0.6)
    }
    onClicked: {
        root.visible = false
        root.restartTapped()
    }

    Timer {
        id: hideTimer

        readonly property RestartOfferAnim anim: RestartOfferAnim {}

        interval: hideTimer.anim.waitDuration
        onTriggered: root.visible = false
    }
}
