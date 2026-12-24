// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config
import io.qt.filenameprovider

// The page that comes in behind the one a finger takes away (StagePager says
// where both are, C++), and the time a page let go takes. The next picture is
// decoded already (Preloader: the same component at the same size, so QML's
// pixmap cache has it); a video comes in as its thumbnail, which covers the
// frame until its first one (VideoCover).
Item {
    id: root

    required property Neighbours neighbours
    required property bool picture
    property bool enabled: true
    readonly property StagePager pager: pages

    // The page left: 1 the next, -1 the previous, to be played now.
    signal turned(int step)

    StagePager {
        id: pages

        enabled: root.enabled && Preferences.swipePages
        picture: root.picture
        width: root.width
        height: root.height
        hasNext: root.neighbours.hasNext
        hasPrevious: root.neighbours.hasPrevious
        onTurned: (step) => root.turned(step)
        onSettlingChanged: {
            if (pages.settling)
                settle.restart()
            else
                settle.stop()
        }
    }

    NumberAnimation {
        id: settle

        readonly property PageAnim anim: PageAnim {}

        target: pages
        property: "position"
        to: pages.goal
        duration: settle.anim.duration
        easing: settle.anim.enterCurve
        onFinished: pages.arrive()
    }

    Rectangle {
        objectName: "comingPage"
        x: pages.x + (pages.vertical ? 0 : pages.side * root.width)
        y: pages.y + (pages.vertical ? pages.side * root.height : 0)
        width: root.width
        height: root.height
        visible: pages.side !== 0
        color: Config.mainColor

        StagePicture {
            anchors.fill: parent
            source: pages.side > 0 ? root.neighbours.nextPicture
                  : pages.side < 0 ? root.neighbours.previousPicture : ""
        }

        StageCover {
            anchors.fill: parent
            source: pages.side > 0 ? root.neighbours.nextCover
                  : pages.side < 0 ? root.neighbours.previousCover : ""
        }
    }
}
