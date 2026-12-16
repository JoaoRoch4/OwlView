// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// The one-column feed's buttons, as the Image Board Helper's (buildFeedNav,
// the user, 2026-12-15: "põe aqueles controles que o Image Board Helper tem
// também"): to the top, the previous post, the next post, to the end. A
// glass pill floating over the list (a layer, never in its layout); the
// list does the jumping (HomeMasonry, MasonryLayout.postStart).
Item {
    id: root

    // What the glass blurs: the list's content under it.
    property Item backdrop: null

    signal toTop()
    signal previous()
    signal next()
    signal toEnd()

    implicitWidth: 48
    implicitHeight: buttons.implicitHeight + 8

    GlassSurface {
        anchors.fill: parent
        backdrop: root.backdrop
        draw: DrawBar {}
    }

    Column {
        id: buttons

        anchors.centerIn: parent

        CircleButton {
            objectName: "navTop"
            source: "../icons/arrow-up-to-line.svg"
            Accessible.name: qsTr("To the top")
            onClicked: root.toTop()
        }
        CircleButton {
            objectName: "navPrev"
            source: "../icons/chevron-up.svg"
            Accessible.name: qsTr("Previous post")
            onClicked: root.previous()
        }
        CircleButton {
            objectName: "navNext"
            source: "../icons/chevron-down.svg"
            Accessible.name: qsTr("Next post")
            onClicked: root.next()
        }
        CircleButton {
            objectName: "navBottom"
            source: "../icons/arrow-down-to-line.svg"
            Accessible.name: qsTr("To the end")
            onClicked: root.toEnd()
        }
    }
}
