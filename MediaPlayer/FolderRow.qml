// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// A folder in the file browser: its icon (open while its files show under it,
// in place), its name, how many media files it holds, and + to add them all.
// 64 dp with a big icon in the portrait feed; a 40 dp header over the rows of
// frames elsewhere. A tap opens or closes it; a hold asks for the item menu.
Item {
    id: root

    property bool feed: false
    property string label
    property string countText
    property bool opened: false
    property string actionText: "+"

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
                anchors.centerIn: parent
                size: root.feed ? 40 : 28
                source: root.opened ? "icons/folder_open.svg" : "icons/folder_closed.svg"
                tint: root.opened ? "white" : Config.highlightColor
            }
        }

        Label {
            Layout.fillWidth: !countLabel.visible
            text: root.label
            color: "white"
            font.pixelSize: 15
            elide: Text.ElideRight
            Layout.maximumWidth: root.width - (root.feed ? 160 : 140)
        }

        Label {
            id: countLabel

            visible: !root.feed && root.countText !== ""
            Layout.fillWidth: true
            text: root.countText
            color: Config.secondaryTextColor
            font.pixelSize: 13
        }

        Label {
            id: actionLabel

            Layout.preferredWidth: root.feed ? 48 : 44
            Layout.fillHeight: true
            text: root.actionText
            color: "white"
            font.pixelSize: 22
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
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
