// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// A bar of text tabs (the design canvas's "Tabs" artboard, the settings'
// kind): the titles in capitals, the open one in the theme's ink over the
// edge's glow (gradient-edge, indigo to violet), the others dim, a press in
// currentLineColor; a hairline under them all. It scrolls sideways when the
// tabs don't fit, keeping the open one in sight. Which tab is open is
// Tabs' (C++): a tap only goes to Tabs.tap(). The glow and the ink come over
// to the open tab as TabAnim says (Animations).
Item {
    id: root

    required property Tabs tabs
    readonly property TabAnim anim: TabAnim {}

    implicitHeight: 44

    // The hairline under them all, below the open one's glow.
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Config.currentLineColor
    }

    ListView {
        id: list

        objectName: "tabList"
        anchors.fill: parent
        orientation: ListView.Horizontal
        spacing: 2
        leftMargin: 12
        rightMargin: 12
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.tabs.entries

        delegate: AbstractButton {
            id: tab

            required property tabEntry modelData
            readonly property bool chosen: root.tabs.current === tab.modelData.key

            objectName: "tab-" + tab.modelData.key
            height: list.height
            leftPadding: 12
            rightPadding: 12
            Accessible.role: Accessible.PageTab
            Accessible.name: tab.modelData.title
            Accessible.selected: tab.chosen
            onClicked: root.tabs.tap(tab.modelData.key)

            background: Rectangle {
                radius: 4
                color: tab.down ? Config.currentLineColor : "transparent"

                // The one mark of what is open, the same under every text
                // tab bar.
                Rectangle {
                    objectName: "tabGlow"
                    opacity: tab.chosen ? 1 : 0
                    visible: opacity > 0
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 2
                    gradient: Gradient {
                        orientation: Gradient.Horizontal

                        GradientStop { position: 0; color: Colors.vulkanIndigo }
                        GradientStop { position: 1; color: Colors.vulkanViolet }
                    }

                    Behavior on opacity {
                        NumberAnimation {
                            duration: root.anim.durationFor(tab.chosen)
                            easing: root.anim.curveFor(tab.chosen)
                        }
                    }
                }
            }

            contentItem: Label {
                text: tab.modelData.title
                verticalAlignment: Text.AlignVCenter
                color: tab.chosen ? Config.secondaryColor : Config.secondaryTextColor
                font.pixelSize: 13

                Behavior on color {
                    ColorAnimation {
                        duration: root.anim.durationFor(tab.chosen)
                        easing: root.anim.curveFor(tab.chosen)
                    }
                }
                font.weight: Font.Medium
                font.letterSpacing: 0.78
                font.capitalization: Font.AllUppercase
            }
        }
    }

    // The open tab in sight, wherever it was opened from (a tap, Back).
    Connections {
        target: root.tabs

        function onCurrentIndexChanged(): void {
            list.positionViewAtIndex(root.tabs.currentIndex, ListView.Contain)
        }
    }
}
