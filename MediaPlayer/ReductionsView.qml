// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The file browser's Conversions tab (the user's request, 2026-10-18): the
// videos being reduced to 1080p, newest first, from ReduceManager (C++:
// VideoReducer's engine, one at a time on a thread of its own). Each line
// shows the picture, the name, what the conversion makes or how far it is
// (worded in C++), and a bar while it runs; ✕ cancels one waiting or in
// progress, or takes it off the list (a copy stays); a tap on a finished one
// plays the copy.
Item {
    id: root

    required property ReduceManager reducer

    // A finished copy to play now.
    signal fileChosen(url file)

    function waiting(status: int): bool {
        return status === ReduceManager.Queued || status === ReduceManager.Running
    }

    // Back to the top, smoothly (a tap on its tab, already on show).
    function toTop(): void {
        scrollTop.run()
    }

    ScrollTop {
        id: scrollTop

        view: list
    }

    ListView {
        id: list

        anchors.fill: parent
        clip: true
        spacing: 4
        model: root.reducer
        boundsBehavior: Flickable.DragAndOvershootBounds
        flickDeceleration: Config.flickDeceleration
        maximumFlickVelocity: Config.flickVelocity

        delegate: ItemDelegate {
            id: line

            required property int index
            required property string title
            required property int status
            required property real progress
            required property string detail
            required property url source
            required property url output
            required property url thumbnail

            width: ListView.view.width
            height: 64
            padding: 0
            onClicked: {
                if (line.status === ReduceManager.Done)
                    root.fileChosen(line.output)
            }

            background: Rectangle {
                color: line.pressed ? Config.frameColor : "transparent"
                radius: 6
            }

            contentItem: RowLayout {
                spacing: 10

                SceneThumbnail {
                    Layout.preferredWidth: 72
                    Layout.preferredHeight: 44
                    Layout.leftMargin: 4
                    radius: 4
                    source: line.output.toString() !== "" ? line.output : line.source
                    thumbnail: line.thumbnail
                    previewEnabled: false
                    icon: Images.iconSource("Movie_Icon")
                    iconSize: 24
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    Label {
                        Layout.fillWidth: true
                        text: line.title
                        color: Config.secondaryColor
                        font.pixelSize: 14
                        elide: Text.ElideMiddle
                    }

                    Label {
                        Layout.fillWidth: true
                        text: line.detail
                        color: line.status === ReduceManager.Failed ? Config.errorColor
                                                                    : Config.secondaryTextColor
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }

                    ProgressBar {
                        Layout.fillWidth: true
                        visible: line.status === ReduceManager.Running
                        indeterminate: line.progress < 0
                        value: Math.max(0, line.progress)
                    }
                }

                // Cancel one waiting or in progress; take a finished one off
                // the list.
                AbstractButton {
                    Layout.preferredWidth: 40
                    Layout.fillHeight: true
                    onClicked: root.waiting(line.status) ? root.reducer.cancel(line.index)
                                                         : root.reducer.remove(line.index)

                    contentItem: Label {
                        text: "✕"
                        color: Config.secondaryColor
                        font.pixelSize: 16
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }
    }

    Label {
        anchors.centerIn: parent
        width: parent.width - 48
        visible: list.count === 0
        text: qsTr("Videos past 1080p60 reduced to 1080p show here. Hold a "
                   + "video and pick “Reduce to 1080p”, or answer when one "
                   + "opens.")
        color: Config.secondaryTextColor
        font.pixelSize: 15
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
    }
}
