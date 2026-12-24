// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import io.qt.filenameprovider

// What is around the entry on show, glued to it (StageStrip says where, C++):
// a picture is decoded as the player's own frame asks it (StagePicture, the
// frame's size), so when it is the one on show it is there at once; a video is
// its thumbnail, a long picture its strips. The one on show is drawn here too,
// under the player's: a long one only here.
Item {
    id: root

    required property StageStrip strip

    x: root.strip.stripX
    y: root.strip.stripY

    Repeater {
        model: root.strip

        delegate: Item {
            id: page

            required property int queueRow
            required property rect place
            required property url picture
            required property url cover
            required property bool tall

            objectName: "stripPage" + page.queueRow
            x: page.place.x
            y: page.place.y
            width: page.place.width
            height: page.place.height

            StagePicture {
                anchors.centerIn: parent
                width: root.strip.width
                height: root.strip.height
                visible: !page.tall
                source: page.tall ? "" : page.picture
            }

            StageCover {
                anchors.fill: parent
                source: page.cover
            }

            LongPicture {
                anchors.fill: parent
                picture: page.tall ? page.picture : ""
            }
        }
    }
}
