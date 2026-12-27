// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import MediaControls
import io.qt.filenameprovider

// The player's top corner (README §1), right to left: the X, the gear (the
// settings), the info card, the small window over other apps, the endless
// scrolling's switch and which way it goes. Split out of Main.qml on 2026-11-20, at the
// user's request; Main.qml places it, fades it and opens what is tapped.
Row {
    id: root

    // The settings or the info card on show: its button lit.
    property bool settingsOn: false
    property bool infoOn: false

    // A video that can go on in the small window (PictureInPicture).
    property bool pipOffered: false

    // A picture or a video on show, which the strip can scroll.
    property bool endlessOffered: false

    signal closeTapped()
    signal settingsTapped()
    signal infoTapped()
    signal pipTapped()
    // Switched already: on is how it is now.
    signal endlessSwitched(on: bool)
    // The same: it goes sideways now, or up and down.
    signal wayTurned(sideways: bool)

    layoutDirection: Qt.RightToLeft
    spacing: 4

    CircleButton {
        objectName: "cornerClose"
        source: "../icons/x.svg"
        iconSize: 24
        // Over the player, dark in both themes: the SVGs' white.
        tint: "transparent"
        Accessible.name: qsTr("Close the video")
        onClicked: root.closeTapped()
    }

    CircleButton {
        objectName: "cornerSettings"
        source: "../icons/settings.svg"
        tint: "transparent"
        active: root.settingsOn
        Accessible.name: qsTr("Settings")
        onClicked: root.settingsTapped()
    }

    CircleButton {
        objectName: "cornerInfo"
        source: ControlImages.plainIconSource("Info_Icon")
        tint: "transparent"
        active: root.infoOn
        Accessible.name: qsTr("Info")
        onClicked: root.infoTapped()
    }

    CircleButton {
        objectName: "cornerPip"
        visible: root.pipOffered
        source: "../icons/picture-in-picture.svg"
        tint: "transparent"
        Accessible.name: qsTr("Small window")
        onClicked: root.pipTapped()
    }
    // Settings' "Endless scrolling" at hand, lit while on (the user,
    // 2026-12-24: "coloque um atalho no player pra rolagen infinita").
    CircleButton {
        objectName: "cornerEndless"
        visible: root.endlessOffered
        source: "../icons/infinity.svg"
        tint: "transparent"
        active: Preferences.swipePages
        Accessible.name: qsTr("Endless scrolling")
        onClicked: {
            Preferences.swipePages = !Preferences.swipePages
            root.endlessSwitched(Preferences.swipePages)
        }
    }
    // Which way it goes, while it is on: the arrows are the way it goes now
    // (the user, 2026-12-26: "para ir para vertical ou para horizontal tinha
    // que ter um toggle, não é mexendo o dedo").
    CircleButton {
        objectName: "cornerWay"
        visible: root.endlessOffered && Preferences.swipePages
        source: Preferences.swipeSideways ? "../icons/arrows-horizontal.svg"
                                          : "../icons/arrows-vertical.svg"
        tint: "transparent"
        Accessible.name: Preferences.swipeSideways ? qsTr("Scrolls sideways")
                                                   : qsTr("Scrolls up and down")
        onClicked: {
            Preferences.swipeSideways = !Preferences.swipeSideways
            root.wayTurned(Preferences.swipeSideways)
        }
    }
}
