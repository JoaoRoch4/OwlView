// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import MediaControls
import Config
import io.qt.filenameprovider

// The home screen's side rail (the user's request, 2026-10-24, in place of
// the bottom bar): every window as a big icon, the tab on show white in a
// pill, the others grey. Pulled sideways, or by ☰, it widens over the content
// and names them; a pull back, a tap on the content or a choice folds it again.
// Three places (the user's request, 2026-11-19): hidden (0 dp), folded (the
// icons) and open (the names). RailSwipe, over the whole home screen, pulls
// it a step left or right with the finger. Left alone it steps down: open,
// hideAfter ms without a finger fold it to the mini rail, which stays
// foldedFor ms before it hides whole (the user's request, 2026-11-20); the
// home screen showing again brings it back folded.
// The tabs (HomeTabs: For you, Folders, Playlists) change the home screen
// through Tabs.tap(); the others open the search, the player, a drawer, the
// link dialog, the settings or the technical info, or end the app (chosen). The list's sort, view and titles went up to the top line
// (HomeTools, 2026-11-19), which hides and comes back with the rail.
Rectangle {
    id: root

    // Home's tabs (Tabs, C++): its first lines, which one is on show; a tap
    // on one goes to Tabs.tap().
    required property Tabs tabs
    property int downloadsActive: 0
    property int conversionsActive: 0
    property bool conversionsAvailable: false
    // Something loaded in the player to go back to.
    property bool canResume: false
    property real topInset: 0
    property real bottomInset: 0
    final property bool expanded: false
    // Out of the screen whole: the content takes its width.
    property bool hidden: false
    // A finger on the home screen (RailSwipe): the rail stays meanwhile.
    property bool touching: false
    // The idle time before the open rail folds (the user's choice: 300 ms
    // on 2026-11-19, a second on 2026-11-20, two since 2026-11-22).
    property int hideAfter: railSlide.anim.waitDuration
    // How long the mini (folded) rail stays before it hides (the user's
    // choice, 2026-11-20).
    property int foldedFor: railSlide.anim.foldedDuration
    // Something else keeps it meanwhile (a menu of the top line open).
    property bool held: false
    // What lies behind it when open over Home's content: its glass blurs
    // it (GlassSurface; never the rail itself nor what holds it).
    property Item backdrop: null

    // Half the first size (the user's request, 2026-10-25).
    readonly property int railWidth: 36
    readonly property int openWidth: 124
    // Its settled width (0 or folded): what the top line's buttons keep
    // clear of it. The content runs under it at its full width (2026-11-20).
    readonly property real restWidth: hidden ? 0 : railWidth
    // The home screen's top line follows it: 1 shown, 0 gone with the rail.
    readonly property real barsShown: 1 - Math.max(0, -shown)
    // -1 hidden, 0 folded, 1 open; follows the finger while pulled.
    property real dragOpen: 0
    property bool dragging: false
    // Where the pull began.
    property real pullFrom: 0
    readonly property real openness: dragging ? dragOpen : hidden ? -1 : expanded ? 1 : 0
    final property real shown: openness

    signal chosen(string key)

    function choose(key: string) {
        root.expanded = false
        root.chosen(key)
    }

    // The width at a place between -1 and 1, and back.
    function widthAt(level: real): real {
        return level < 0 ? root.railWidth * (1 + level)
                         : root.railWidth + (root.openWidth - root.railWidth) * level
    }

    function levelAt(w: real): real {
        return w < root.railWidth ? w / root.railWidth - 1
                                  : (w - root.railWidth) / (root.openWidth - root.railWidth)
    }

    function beginPull(): void {
        root.pullFrom = root.shown
        root.dragOpen = root.shown
        root.dragging = true
    }

    // dx: the finger's way from where the pull began, in px.
    function pull(dx: real): void {
        const w = root.widthAt(root.pullFrom) + dx
        root.dragOpen = root.levelAt(Math.max(0, Math.min(root.openWidth, w)))
    }

    // A step on past 0.35 of it, as EdgeDrag; a flick (px/s) one step its way.
    function endPull(velocity: real): void {
        const at = root.dragOpen
        let level = 0
        if (velocity > 600)
            level = Math.min(1, Math.floor(at) + 1)
        else if (velocity < -600)
            level = Math.max(-1, Math.ceil(at) - 1)
        else if (at > root.pullFrom)
            level = Math.min(1, Math.floor(at + 0.65))
        else
            level = Math.max(-1, Math.ceil(at - 0.65))
        root.hidden = level === -1
        root.expanded = level === 1
        root.dragging = false
        root.rest()
    }

    // Folded, and the idle time from the start.
    function wake(): void {
        root.hidden = false
        root.expanded = false
        root.rest()
    }

    function canRest(): bool {
        return root.visible && !root.hidden && !root.touching && !root.dragging
                && !root.held
    }

    // Open, it folds first (hideAfter); folded, it hides (foldedFor). Set
    // here, not bound: the timer restarts on the step's own change, before
    // a binding on expanded would be sure to have moved.
    function rest(): void {
        if (!root.canRest()) {
            idle.stop()
            return
        }
        idle.interval = root.expanded ? root.hideAfter : root.foldedFor
        idle.restart()
    }

    onTouchingChanged: root.rest()
    onHeldChanged: root.rest()
    onExpandedChanged: root.rest()
    onVisibleChanged: {
        if (root.visible)
            root.wake()
        else
            idle.stop()
    }
    Component.onCompleted: root.rest()

    Timer {
        id: idle

        onTriggered: {
            if (!root.canRest())
                return
            if (root.expanded)
                root.expanded = false  // onExpandedChanged starts foldedFor
            else
                root.hidden = true
        }
    }

    // Coming in it eases out; going away it gathers speed (easing-exit),
    // its glass and shadow along.
    Behavior on shown {
        enabled: !root.dragging

        NumberAnimation {
            id: railSlide

            // Opening when it heads past where it is (RailAnim: Animations,
            // with the waits above).
            readonly property RailAnim anim: RailAnim {}

            duration: railSlide.anim.durationFor(root.openness >= root.shown)
            easing: railSlide.anim.curveFor(root.openness >= root.shown)
        }
    }

    width: widthAt(shown)
    color: "transparent"
    clip: true

    // The rail as frosted glass (the Vulkanic Ashes, 2026-11-20).
    GlassSurface {
        anchors.fill: parent
        backdrop: root.backdrop
        draw: DrawBar {}
        shown: Math.min(1, root.shown + 1)
    }

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Config.currentLineColor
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
                glyph: ControlImages.plainIconSource("Menu_Icon")
                showLabel: false
                onClicked: root.expanded = !root.expanded
            }

            // The tabs, as Tabs has them.
            Repeater {
                model: root.tabs.entries

                delegate: RailItem {
                    required property tabEntry modelData

                    key: modelData.key
                    label: modelData.title
                    glyph: Qt.resolvedUrl("../icons/" + modelData.icon + ".svg")
                    isTab: true
                }
            }

            RailItem {
                key: "search"
                label: qsTr("Search")
                glyph: Qt.resolvedUrl("../icons/search.svg")
            }

            // The tags window, empty.
            RailItem {
                key: "tags"
                label: qsTr("Tags")
                glyph: Qt.resolvedUrl("../icons/tag.svg")
            }

            Rectangle {
                x: 8
                width: parent.width - 16
                height: 1
                color: Config.currentLineColor
            }

            RailItem {
                visible: root.canResume
                key: "player"
                label: qsTr("Now playing")
                glyph: Qt.resolvedUrl("../icons/play.svg")
            }

            // The playlist drawer, over the home screen.
            RailItem {
                key: "playlist"
                label: qsTr("Playlist")
                glyph: Qt.resolvedUrl("../icons/list.svg")
            }

            RailItem {
                key: "files"
                label: qsTr("Files")
                glyph: Qt.resolvedUrl("../icons/file_drawer.svg")
            }

            RailItem {
                key: "downloads"
                label: qsTr("Downloads")
                glyph: Qt.resolvedUrl("../icons/download.svg")
                count: root.downloadsActive
            }

            RailItem {
                visible: root.conversionsAvailable
                key: "conversions"
                label: qsTr("Conversions")
                glyph: Qt.resolvedUrl("../icons/shrink.svg")
                count: root.conversionsActive
            }

            RailItem {
                key: "link"
                label: qsTr("Open link")
                glyph: Qt.resolvedUrl("../icons/link.svg")
            }

            RailItem {
                key: "settings"
                label: qsTr("Settings")
                glyph: Qt.resolvedUrl("../icons/settings.svg")
            }

            // The app and the phone it runs on (AppInfo).
            RailItem {
                key: "info"
                label: qsTr("Technical info")
                glyph: Qt.resolvedUrl("../icons/info.svg")
            }

            // Ends the app, its server too.
            RailItem {
                key: "quit"
                label: qsTr("Quit")
                glyph: Qt.resolvedUrl("../icons/power.svg")
            }
        }
    }

    // A 40 dp line: the icon (20 dp) centered in the folded rail, in a pill
    // that stretches as the rail opens; the name fades in beside it.
    component RailItem: AbstractButton {
        id: item

        property string key
        property string label
        property url glyph
        property int count: 0
        property bool showLabel: true
        // One of Home's tabs (the others open something: chosen).
        property bool isTab: false
        // A switch's item while it is on, lit as the tab on show.
        property bool lit: false
        readonly property bool selected: lit || (item.isTab && item.key === root.tabs.current)
        readonly property color tint: selected ? Config.secondaryColor : Config.secondaryTextColor

        objectName: item.key !== "" ? "rail_" + item.key : ""
        width: parent ? parent.width : 0
        height: 40
        Accessible.name: label
        onClicked: {
            if (item.isTab) {
                root.expanded = false
                root.tabs.tap(item.key)
            } else if (item.key !== "") {
                root.choose(item.key)
            }
        }

        background: Rectangle {
            x: 2
            y: 4
            width: Math.max(32, item.width - 4)
            height: 32
            radius: 16
            color: item.down ? Config.pressedColor
                 : item.selected ? Config.activeColor : "transparent"
        }

        contentItem: Item {
            Icon {
                id: mark

                x: 18 - width / 2 - item.leftPadding
                anchors.verticalCenter: parent.verticalCenter
                size: 20
                source: item.glyph
                tint: item.tint
            }

            // The number waiting or under way, while any are.
            Rectangle {
                visible: item.count > 0
                x: mark.x + mark.width - 6
                y: mark.y - 5
                width: Math.max(12, countText.implicitWidth + 6)
                height: 12
                radius: 6
                // NEW and the counts: vulkan-violet, white, in both themes.
                color: Config.badgeColor

                Label {
                    id: countText

                    anchors.centerIn: parent
                    text: String(item.count)
                    color: SmallCountText.color
                    font: SmallCountText.font
                }
            }

            Label {
                visible: item.showLabel && root.shown > 0
                opacity: Math.max(0, root.shown)
                x: 38 - item.leftPadding
                width: root.openWidth - 42
                anchors.verticalCenter: parent.verticalCenter
                text: item.label
                color: item.selected ? ChipText.color : ChipText.dimColor
                font: ChipText.font
                elide: Text.ElideRight
            }
        }
    }
}
