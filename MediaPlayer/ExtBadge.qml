// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick

// A frame's file type in its top right corner ("mp4"): big white letters
// with a thick black edge, readable on any picture. Qt's Text outline is one
// pixel, so black copies around it make the edge.
Item {
    id: root

    property string text
    // 34 dp in a feed frame (one across), 26 in the rows.
    property bool large: false
    readonly property real edge: large ? 2.5 : 2

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight

    Repeater {
        model: [[-1, -1], [1, -1], [-1, 1], [1, 1], [0, -1.2], [0, 1.2],
                [-1.2, 0], [1.2, 0]]

        Text {
            required property var modelData

            x: modelData[0] * root.edge
            y: modelData[1] * root.edge
            text: root.text
            font: label.font
            color: "black"
        }
    }

    Text {
        id: label

        text: root.text
        font.pixelSize: root.large ? 34 : 26
        font.bold: true
        lineHeight: 1
        color: "white"
        style: Text.Outline
        styleColor: "black"
    }
}
