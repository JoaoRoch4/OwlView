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
    // Where the outline's copies sit, in edges.
    readonly property list<point> offsets: [
        Qt.point(-1, -1), Qt.point(1, -1), Qt.point(-1, 1), Qt.point(1, 1),
        Qt.point(0, -1.2), Qt.point(0, 1.2), Qt.point(-1.2, 0), Qt.point(1.2, 0)
    ]

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight

    Repeater {
        model: root.offsets

        Text {
            required property point modelData

            x: modelData.x * root.edge
            y: modelData.y * root.edge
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
