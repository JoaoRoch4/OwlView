// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import Config
import io.qt.filenameprovider

// A folder in the file browser: its icon (what its name says, FolderIcons;
// else a folder, open while its files show under it, in place), its name, how many media files it holds, and + to add them all.
// 64 dp with a big icon in the portrait feed; a 40 dp header over the rows of
// frames elsewhere. A tap opens or closes it; a hold asks for the item menu.
Item {
    id: root

    property bool feed: false
    property string label
    property string countText
    property bool opened: false
    // The button's icon (icons/<name>.svg): "plus", or "check" once added.
    property string actionIcon: "plus"
    // Its files are going into the playlist: a spinner in the action's place
    // (README §9), then the check.
    property bool busy: false

    signal tapped()
    signal held(real x, real y)
    signal actionClicked()

    implicitHeight: feed ? 64 : 40

    function pressedOn(item: Item, x: real, y: real): bool {
        return item.visible && item.contains(item.mapFromItem(root, x, y))
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 4
        anchors.rightMargin: root.feed ? 4 : 0
        spacing: 10

        Item {
            Layout.preferredWidth: root.feed ? 96 : 28
            Layout.preferredHeight: root.feed ? 54 : 28

            Icon {
                objectName: "folderIcon"
                anchors.centerIn: parent
                size: root.feed ? 40 : 28
                source: "../icons/" + FolderIcons.nameOf(root.label, root.opened) + ".svg"
                tint: root.opened ? Config.secondaryColor : Config.highlightColor
            }
        }

        Label {
            Layout.fillWidth: !countLabel.visible
            text: root.label
            color: BodyText.color
            font: BodyText.font
            elide: Text.ElideRight
            Layout.maximumWidth: root.width - (root.feed ? 160 : 140)
        }

        Label {
            id: countLabel

            visible: !root.feed && root.countText !== ""
            Layout.fillWidth: true
            text: root.countText
            color: DetailText.color
            font: DetailText.font
        }

        Item {
            id: actionLabel

            objectName: "folderAction"
            Layout.preferredWidth: root.feed ? 48 : 44
            Layout.fillHeight: true

            Icon {
                anchors.centerIn: parent
                visible: !root.busy
                source: "../icons/" + root.actionIcon + ".svg"
                size: 22
            }

            // A half ring turning once in 0.9 s.
            Shape {
                anchors.centerIn: parent
                width: 20
                height: 20
                visible: root.busy

                ShapePath {
                    strokeColor: Config.highlightColor
                    strokeWidth: 2.5
                    fillColor: "transparent"
                    capStyle: ShapePath.FlatCap

                    PathAngleArc {
                        centerX: 10
                        centerY: 10
                        radiusX: 8.75
                        radiusY: 8.75
                        startAngle: -135
                        sweepAngle: 180
                    }
                }

                RotationAnimator on rotation {
                    id: spin

                    readonly property SpinAnim anim: SpinAnim {}

                    running: root.busy && root.visible
                    from: 0
                    to: spin.anim.turn
                    duration: spin.anim.duration
                    loops: spin.anim.loops
                }
            }
        }
    }

    TapHandler {
        longPressThreshold: Preferences.holdSeconds
        onTapped: (eventPoint) => {
            if (root.pressedOn(actionLabel, eventPoint.position.x, eventPoint.position.y))
                root.actionClicked()
            else
                root.tapped()
        }
        onLongPressed: {
            const x = point.pressPosition.x
            const y = point.pressPosition.y
            if (!root.pressedOn(actionLabel, x, y))
                root.held(x, y)
        }
    }
}
