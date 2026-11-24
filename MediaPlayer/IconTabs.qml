// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// Icon tabs (the design canvas's "Tabs" artboard, the file browser's kind):
// a header button per tab, the open one lit (currentLineColor) and in the
// ink, the others dim, a count of what is under way in a violet badge.
// Its tabs go straight into the header's RowLayout, beside its other
// buttons, and narrow with them. Which is open is Tabs' (C++): a tap only
// goes to Tabs.tap().
Repeater {
    id: root

    required property Tabs tabs

    model: root.tabs.entries

    delegate: HeaderButton {
        id: tab

        required property tabEntry modelData
        readonly property bool chosen: root.tabs.current === tab.modelData.key

        objectName: "tab-" + tab.modelData.key
        source: "icons/" + tab.modelData.icon + ".svg"
        tint: tab.chosen ? Config.secondaryColor : Config.secondaryTextColor
        active: tab.chosen
        Accessible.role: Accessible.PageTab
        Accessible.name: tab.modelData.title
        Accessible.selected: tab.chosen
        onClicked: root.tabs.tap(tab.modelData.key)

        // NEW and the counts: vulkan-violet, white, in both themes.
        Rectangle {
            objectName: "tabCount"
            visible: tab.modelData.count > 0
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 2
            width: 14
            height: 14
            radius: 7
            color: Config.badgeColor

            Label {
                anchors.centerIn: parent
                text: tab.modelData.count
                color: "white"
                font.pixelSize: 9
                font.bold: true
            }
        }
    }
}
