// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtMultimedia
import io.qt.filenameprovider

// The live statistics over the video (the user, 2026-12-24: "igual as
// estatísticas para nerd do YouTube, só que também com informações do
// celular"): the graph of the frames' times, what the video is and how its
// frames reach the screen, and what the phone is doing. All of it is
// VideoStats' (C++, on a thread of its own while this is on show); this only
// lays it out. The ground and the graph are FrameGraph's GLES shader.
//
// No modal: the video goes on under it, and a touch on it is the video's.
// Only the X is its own.
Item {
    id: root

    required property MediaPlayer player
    // What decodes the video, worded (MediaInfo).
    property string decoder: ""
    // The user switched it on: it stays until the X, one video after another.
    property bool on: false
    // Whether there is a video to look at.
    property bool offered: true
    // The video's lines and the phone's side by side (landscape).
    property bool wide: false

    readonly property DrawStats draw: DrawStats {}

    implicitWidth: root.wide ? root.draw.wideWidth : root.draw.columnWidth
    implicitHeight: content.implicitHeight + 2 * root.draw.padding
    visible: root.on && root.offered

    VideoStats {
        id: stats

        player: root.player
        window: root.Window.window
        decoder: root.decoder
        active: root.visible
    }

    // Where GLES can't draw it: the same ground, and no graph.
    Rectangle {
        objectName: "statsPlainGround"
        anchors.fill: parent
        visible: !graph.drawn
        radius: root.draw.radius
        color: root.draw.ground
        border.color: root.draw.edgeColor
    }

    FrameGraph {
        id: graph

        objectName: "statsGraph"
        anchors.fill: parent
        stats: stats
        draw: root.draw
        graphArea: Qt.rect(content.x + graphRoom.x, content.y + graphRoom.y,
                           graphRoom.width, graphRoom.height)
    }

    // A line's name and what it says, one under the other.
    component Lines: Column {
        id: lines

        property list<infoRow> rows

        spacing: root.draw.spacing

        Repeater {
            model: lines.rows.length

            Item {
                id: line

                required property int index
                // The list may be shorter already than the lines on show.
                readonly property bool there: line.index < lines.rows.length

                width: lines.width
                implicitHeight: Math.max(name.implicitHeight, value.implicitHeight)

                DrawnText {
                    id: name

                    objectName: "statsLabel"
                    look: PictureCaptionText
                    width: root.draw.labelWidth
                    elide: Text.ElideRight
                    text: line.there ? lines.rows[line.index].label : ""
                }

                DrawnText {
                    id: value

                    objectName: "statsValue"
                    look: PictureCaptionText
                    color: PictureCaptionText.strongColor
                    anchors.left: name.right
                    anchors.right: parent.right
                    wrapMode: Text.Wrap
                    text: line.there ? lines.rows[line.index].value : ""
                }
            }
        }
    }

    Column {
        id: content

        x: root.draw.padding
        y: root.draw.padding
        width: root.width - 2 * root.draw.padding
        spacing: 2 * root.draw.spacing

        DrawnText {
            look: SmallPictureText
            text: qsTr("Statistics")
        }

        Item {
            id: graphRoom

            width: parent.width
            height: root.draw.graphHeight
            visible: graph.drawn
        }

        DrawnText {
            objectName: "statsGraphNote"
            look: PictureCaptionText
            width: parent.width
            visible: graph.drawn && text !== ""
            wrapMode: Text.Wrap
            text: stats.graphNote
        }

        Grid {
            id: columns

            // One's width; the phone's go under the video's in portrait.
            readonly property real each: root.wide ? (width - columnSpacing) / 2 : width

            width: parent.width
            columns: root.wide ? 2 : 1
            columnSpacing: root.draw.padding
            rowSpacing: root.draw.padding

            Lines {
                objectName: "statsVideo"
                width: columns.each
                rows: stats.video
            }

            Lines {
                objectName: "statsPhone"
                width: columns.each
                rows: stats.phone
            }
        }
    }

    CircleButton {
        objectName: "statsClose"
        anchors.top: parent.top
        anchors.right: parent.right
        source: "../icons/x.svg"
        iconSize: 18
        // Over the player, dark in both themes: the SVGs' white.
        tint: "transparent"
        Accessible.name: qsTr("Close the statistics")
        onClicked: root.on = false
    }
}
