// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material

// The video's middle, YouTube's way (the user's request of 2026-11-16):
// previous, play or pause and next, large and round over the video while the
// controls show; Main.qml keeps the controls up while paused, so ▶ waits
// there. Named for the screen tests: centerPrevious, centerPlay, centerNext.
Row {
    id: root

    property bool playing: false
    // Previous and next: not for a picture or a single entry.
    property bool canSkip: true

    signal playTapped()
    signal previousTapped()
    signal nextTapped()

    // A round button with an icon, on a dark disc that keeps it readable on
    // a light frame.
    component Disc: AbstractButton {
        id: disc

        property url source
        property int diameter: 56
        property int iconSize: 28

        implicitWidth: disc.diameter
        implicitHeight: disc.diameter

        background: Rectangle {
            radius: width / 2
            color: disc.down ? Qt.rgba(0, 0, 0, 0.7) : Qt.rgba(0, 0, 0, 0.45)
        }
        contentItem: Item {
            Image {
                anchors.centerIn: parent
                width: disc.iconSize
                height: disc.iconSize
                sourceSize.width: disc.iconSize
                sourceSize.height: disc.iconSize
                fillMode: Image.PreserveAspectFit
                source: disc.source
            }
        }
    }

    spacing: 40

    Disc {
        objectName: "centerPrevious"
        anchors.verticalCenter: parent.verticalCenter
        visible: root.canSkip
        source: ControlImages.plainIconSource("Previous_Icon")
        Accessible.name: qsTr("Previous")
        onClicked: root.previousTapped()
    }

    Disc {
        objectName: "centerPlay"
        anchors.verticalCenter: parent.verticalCenter
        diameter: 76
        iconSize: 36
        source: root.playing ? ControlImages.plainIconSource("Stop_Icon")
                             : ControlImages.plainIconSource("Play_Icon")
        Accessible.name: root.playing ? qsTr("Pause") : qsTr("Play")
        onClicked: root.playTapped()
    }

    Disc {
        objectName: "centerNext"
        anchors.verticalCenter: parent.verticalCenter
        visible: root.canSkip
        source: ControlImages.plainIconSource("Next_Icon")
        Accessible.name: qsTr("Next")
        onClicked: root.nextTapped()
    }
}
