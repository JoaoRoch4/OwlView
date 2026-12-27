// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// Where the processor went (Profiler, C++): a row per call, each function
// under its caller and as wide as the time it took, itself and what it
// called. A tap on a block makes the graph that block's; its callers stay
// over it, whole, and a tap on one of them goes back.
Flickable {
    id: root

    readonly property int rowHeight: 24
    // Blue for the app, orange for Qt, green for the libraries that come with
    // it: three any eye tells apart, on either ground. The rest is grey.
    readonly property list<color> hues: Colors.light ? ["#257de0", "#f47230", "#00b894"]
                                                     : ["#338ced", "#e76624", "#00a888"]

    function hueOf(owner: int): color {
        return owner < root.hues.length ? root.hues[owner] : Config.fieldColor
    }

    contentWidth: width
    contentHeight: Profiler.rows * root.rowHeight
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    // A block narrower than this many pixels is no use to an eye or a finger.
    Binding {
        target: Profiler
        property: "least"
        value: 3 / Math.max(1, root.width)
    }

    Repeater {
        model: Profiler.blocks

        delegate: AbstractButton {
            id: block

            required property flameBlock modelData

            objectName: "flame-" + block.modelData.node
            x: block.modelData.left * root.width
            y: block.modelData.depth * root.rowHeight
            // A gap between two of them, and between two rows.
            width: Math.max(1, block.modelData.width * root.width - 1)
            height: root.rowHeight - 1
            padding: 0
            focusPolicy: Qt.NoFocus
            opacity: block.modelData.above ? 0.6 : 1
            Accessible.name: block.modelData.label
            onClicked: Profiler.focus = block.modelData.node

            contentItem: Label {
                visible: block.width > 28
                leftPadding: 4
                rightPadding: 4
                text: block.modelData.label
                // The end says more than the namespaces it starts with.
                elide: Text.ElideLeft
                verticalAlignment: Text.AlignVCenter
                color: block.modelData.owner < root.hues.length ? "white" : Config.secondaryColor
                font.pixelSize: 11
            }

            background: Rectangle {
                radius: 2
                color: root.hueOf(block.modelData.owner)
                border.width: block.modelData.node === Profiler.focus ? 1 : 0
                border.color: Config.secondaryColor
            }
        }
    }
}
