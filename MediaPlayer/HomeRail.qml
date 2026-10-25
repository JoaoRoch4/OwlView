// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import MediaControls
import Config

// The home screen's side rail (the user's request, 2026-10-24, in place of
// the bottom bar): every window as a big icon, the tab on show white in a
// pill, the others grey. Pulled sideways, or by ☰, it widens over the content
// and names them; a pull back, a tap on the scrim or a choice folds it again.
// The tabs (For you, Folders, Playlists) change the home screen; the others
// open the player, a drawer, the link dialog or the settings (chosen).
Rectangle {
    id: root

    property string tab
    property int downloadsActive: 0
    property int conversionsActive: 0
    property bool conversionsAvailable: false
    // Something loaded in the player to go back to.
    property bool canResume: false
    property real topInset: 0
    property real bottomInset: 0
    property bool expanded: false

    readonly property int railWidth: 72
    readonly property int openWidth: 248
    // 0 folded, 1 open; follows the finger while pulled.
    property real dragOpen: 0
    property bool dragging: false
    readonly property real openness: dragging ? dragOpen : expanded ? 1 : 0
    property real shown: openness

    signal chosen(string key)

    function choose(key: string) {
        root.expanded = false
        root.chosen(key)
    }

    Behavior on shown {
        enabled: !root.dragging

        NumberAnimation {
            duration: 220
            easing.type: Easing.OutCubic
        }
    }

    width: railWidth + (openWidth - railWidth) * shown
    color: "#1b1b1b"
    clip: true

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Qt.rgba(1, 1, 1, 0.08)
    }

    // A pull sideways opens or folds it, at the finger's speed (EdgeDrag's
    // rules: past a third of the way, or a flick).
    DragHandler {
        property real from: 0
        property real velocity: 0

        target: null
        yAxis.enabled: false

        onActiveChanged: {
            if (active) {
                from = root.shown
                root.dragOpen = from
                root.dragging = true
                return
            }
            const open = velocity > 600 || (velocity > -600 && root.dragOpen > 0.35)
            root.dragging = false
            root.expanded = open
        }
        onActiveTranslationChanged: {
            if (!active)
                return
            velocity = centroid.velocity.x
            root.dragOpen = Math.max(0, Math.min(1, from + activeTranslation.x
                                                       / (root.openWidth - root.railWidth)))
        }
    }

    Flickable {
        anchors.fill: parent
        anchors.topMargin: root.topInset
        anchors.bottomMargin: root.bottomInset
        contentHeight: column.height
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: column

            width: parent.width
            topPadding: 8
            bottomPadding: 8

            RailItem {
                label: root.expanded ? qsTr("Hide the names") : qsTr("Show the names")
                glyph: ControlImages.iconSource("Menu_Icon")
                showLabel: false
                onClicked: root.expanded = !root.expanded
            }

            RailItem {
                key: "foryou"
                label: qsTr("For you")
                glyph: Qt.resolvedUrl("icons/house.svg")
            }

            RailItem {
                key: "folders"
                label: qsTr("Folders")
                glyph: Qt.resolvedUrl("icons/folder_closed.svg")
            }

            RailItem {
                key: "playlists"
                label: qsTr("Playlists")
                glyph: ControlImages.iconSource("Playlist_Icon")
            }

            Rectangle {
                x: 16
                width: parent.width - 32
                height: 1
                color: Qt.rgba(1, 1, 1, 0.08)
            }

            RailItem {
                visible: root.canResume
                key: "player"
                label: qsTr("Now playing")
                glyph: ControlImages.plainIconSource("Play_Icon")
            }

            RailItem {
                key: "files"
                label: qsTr("Files")
                glyph: Qt.resolvedUrl("icons/folder_open.svg")
            }

            RailItem {
                key: "downloads"
                label: qsTr("Downloads")
                glyph: Qt.resolvedUrl("icons/download.svg")
                count: root.downloadsActive
            }

            RailItem {
                visible: root.conversionsAvailable
                key: "conversions"
                label: qsTr("Conversions")
                glyph: Qt.resolvedUrl("icons/shrink.svg")
                count: root.conversionsActive
            }

            RailItem {
                key: "link"
                label: qsTr("Open link")
                glyph: Qt.resolvedUrl("icons/link.svg")
            }

            RailItem {
                key: "settings"
                label: qsTr("Settings")
                glyph: Qt.resolvedUrl("icons/settings.svg")
            }
        }
    }

    // A 56 dp line: the icon (28 dp) centered in the folded rail, in a pill
    // that stretches as the rail opens; the name fades in beside it.
    component RailItem: AbstractButton {
        id: item

        property string key
        property string label
        property url glyph
        property int count: 0
        property bool showLabel: true
        readonly property bool selected: key !== "" && key === root.tab
        readonly property color tint: selected ? "white" : Config.secondaryTextColor

        width: parent ? parent.width : 0
        height: 56
        Accessible.name: label
        onClicked: {
            if (item.key !== "")
                root.choose(item.key)
        }

        background: Rectangle {
            x: 8
            y: 8
            width: Math.max(56, item.width - 16)
            height: 40
            radius: 20
            color: item.down ? Qt.rgba(1, 1, 1, 0.12)
                 : item.selected ? Config.activeColor : "transparent"
        }

        contentItem: Item {
            Icon {
                id: mark

                x: 36 - width / 2 - item.leftPadding
                anchors.verticalCenter: parent.verticalCenter
                size: 28
                source: item.glyph
                tint: item.tint
            }

            // The number waiting or under way, while any are.
            Rectangle {
                visible: item.count > 0
                x: mark.x + mark.width - 8
                y: mark.y - 6
                width: Math.max(16, countText.implicitWidth + 8)
                height: 16
                radius: 8
                color: Config.highlightColor

                Label {
                    id: countText

                    anchors.centerIn: parent
                    text: String(item.count)
                    color: Config.mainColor
                    font.pixelSize: 10
                    font.bold: true
                }
            }

            Label {
                visible: item.showLabel && root.shown > 0
                opacity: root.shown
                x: 72 - item.leftPadding
                width: root.openWidth - 88
                anchors.verticalCenter: parent.verticalCenter
                text: item.label
                color: item.selected ? "white" : "#d0d0d0"
                font.pixelSize: 15
                font.weight: Font.Medium
                elide: Text.ElideRight
            }
        }
    }
}
