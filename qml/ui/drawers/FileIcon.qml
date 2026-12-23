// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Config
import MediaControls

// What stands for a file with no picture: its type's page (icons/types/) with
// the extension on a label across its top, sticking out on the left (the
// user, 2026-12-23: "Escreve o nome da extensão topo assim", with SVG Repo's
// PNG icon). The label is written here, not in the SVGs, so any extension
// gets its own.
Item {
    id: root

    property url source
    // "mp4"; empty (a link, a download with no file yet): no label.
    property string extension
    property int size: 48
    // The SVGs' own grid, 24 across.
    readonly property real unit: size / 24

    implicitWidth: size
    implicitHeight: size
    layer.enabled: Config.monochrome
    layer.effect: GreyEffect {}

    Image {
        objectName: "filePage"
        anchors.fill: parent
        source: root.source
        sourceSize.width: root.size
        sourceSize.height: root.size
    }

    // The two colours of the bar's icons (icons/bar/): the same in every
    // theme but Monochrome (GreyEffect).
    Rectangle {
        objectName: "fileLabel"
        visible: root.extension !== ""
        x: root.unit
        y: 6 * root.unit
        width: 17 * root.unit
        height: 7.6 * root.unit
        radius: root.unit
        color: "#5B2067"
        border.width: Math.max(1, 0.6 * root.unit)
        border.color: "#21A1DE"

        Text {
            objectName: "fileLabelText"
            anchors.fill: parent
            leftPadding: 1.2 * root.unit
            rightPadding: 1.2 * root.unit
            text: root.extension.toUpperCase()
            color: "white"
            font.bold: true
            // As large as the label takes, narrower for a long one.
            font.pixelSize: Math.max(1, Math.round(6 * root.unit))
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 4
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
}
