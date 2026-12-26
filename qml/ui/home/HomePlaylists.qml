// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import MediaControls
import Config
import io.qt.filenameprovider

// The home screen's Playlists (README §0): first the lists that are always
// there, as the drawer's tabs (🕘 History, 🌐 Online, 📱 Device; the user's
// request of 2026-11-18), each opening in the playlist drawer; then each
// playlist with its cover (the first
// entry's picture, with the count and the playlist icon over its right part
// and the edge of a stack above it), its name and "3 items · 12:04"; then
// "New playlist". A tap plays one from its first entry (Main.qml: an empty
// one opens the playlist drawer instead); its ⋮ plays it, opens it in the
// playlist drawer, renames it or closes it.
ListView {
    id: root

    required property PlaylistLibrary library
    required property HomeFeed feed
    // Room kept free at the top: Home's top line floats over it (2026-11-20).
    property real topInset: 0
    // Each change brings the list back to its top (a tap on the rail's tab
    // already on show, 2026-11-20).
    property int toTopCount: 0
    // A pull down at its top: Home's top line comes back (2026-11-20).
    signal pulledDown()
    // Where the list is from its top, as it scrolls: Home's top line
    // comes back when it goes up (IdleHide.follow).
    signal scrolled(real y)

    onVerticalOvershootChanged: {
        if (verticalOvershoot < -24)
            root.pulledDown()
    }

    onContentYChanged: {
        root.scrolled(contentY - originY)
    }

    onToTopCountChanged: scrollTop.run()

    ScrollTop {
        id: scrollTop

        view: root
    }

    TopRest {
        view: root
    }

    // Back to where it was (Back, HomeScreen.reopen).
    function scrollTo(y: real): void {
        scrollGoal.go(y)
    }

    ScrollGoal {
        id: scrollGoal

        view: root
    }
    // The fixed lists; none without it.
    property MediaLists lists: null

    signal chosen(int row)
    // Shown in the playlist drawer, over the home screen.
    signal opened(int row)
    // A fixed list's tab ("history", "online", "device"), for the drawer.
    signal listOpened(string tab)

    model: root.library
    topMargin: 4 + root.topInset
    bottomMargin: 24
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity

    // A list that is always there: its tab's sign where a playlist has its
    // cover, its name and how many it holds.
    component FixedRow: AbstractButton {
        id: fixed

        // Its icon (icons/<name>.svg) on the frame.
        property string iconName
        property string title
        property string summary

        implicitHeight: 88
        leftPadding: 16
        rightPadding: 16
        topPadding: 10
        bottomPadding: 10
        Accessible.name: fixed.title

        background: Rectangle {
            color: fixed.down ? Config.currentLineColor : "transparent"
        }

        contentItem: RowLayout {
            spacing: 16

            Rectangle {
                Layout.preferredWidth: 120
                Layout.preferredHeight: 68
                radius: 6
                color: Config.frameColor

                Icon {
                    anchors.centerIn: parent
                    source: "../icons/" + fixed.iconName + ".svg"
                    size: 28
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3

                Label {
                    Layout.fillWidth: true
                    text: fixed.title
                    color: NameText.color
                    font: NameText.font
                    elide: Text.ElideRight
                }

                Label {
                    Layout.fillWidth: true
                    text: fixed.summary
                    color: DetailText.color
                    font: DetailText.font
                    elide: Text.ElideRight
                }
            }
        }
    }

    header: Column {
        width: root.width
        visible: root.lists !== null
        height: visible ? implicitHeight : 0

        FixedRow {
            objectName: "fixed_history"
            width: root.width
            iconName: "history"
            title: root.lists !== null ? root.lists.history.title : ""
            summary: root.lists !== null ? root.feed.playlistSummary(root.lists.history.count, 0) : ""
            onClicked: root.listOpened("history")
        }

        FixedRow {
            objectName: "fixed_online"
            width: root.width
            iconName: "globe"
            title: root.lists !== null ? root.lists.online.title : ""
            summary: root.lists !== null ? root.feed.playlistSummary(root.lists.online.count, 0) : ""
            onClicked: root.listOpened("online")
        }

        FixedRow {
            objectName: "fixed_device"
            width: root.width
            iconName: "smartphone"
            title: root.lists !== null ? root.lists.device.title : ""
            summary: root.lists !== null ? root.feed.playlistSummary(root.lists.device.count, 0) : ""
            onClicked: root.listOpened("device")
        }
    }

    delegate: AbstractButton {
        id: row

        required property int index
        required property string name
        required property int count
        required property real durationMs
        required property url cover

        objectName: "playlistRow" + row.index
        width: root.width
        implicitHeight: 88
        leftPadding: 16
        rightPadding: 16
        topPadding: 10
        bottomPadding: 10
        Accessible.name: row.name
        onClicked: root.chosen(row.index)

        background: Rectangle {
            color: row.down ? Config.currentLineColor : "transparent"
        }

        contentItem: RowLayout {
            spacing: 16

            Item {
                Layout.preferredWidth: 120
                Layout.preferredHeight: 68

                Rectangle {
                    anchors.fill: parent
                    color: Config.frameColor

                    ThumbBlur {
                        anchors.fill: parent

                        Image {
                            anchors.fill: parent
                            source: row.cover
                            sourceSize.width: 256
                            sourceSize.height: 256
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            visible: status === Image.Ready
                        }
                    }

                    Rectangle {
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.right: parent.right
                        width: Math.round(parent.width * 0.42)
                        color: Config.overlayColor

                        Column {
                            anchors.centerIn: parent
                            spacing: 2

                            Label {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: String(row.count)
                                // Over the overlay, dark in both themes.
                                color: CoverCountText.color
                                font: CoverCountText.font
                            }

                            Icon {
                                anchors.horizontalCenter: parent.horizontalCenter
                                size: 18
                                // The player bar's, in its own colours.
                                source: ControlImages.barIcon("playlist")
                                tint: "transparent"
                            }
                        }
                    }
                }

                // The rounded corners (as HomeTile's), in the row's color.
                Rectangle {
                    x: -3
                    y: -3
                    width: parent.width + 6
                    height: parent.height + 6
                    radius: 9
                    color: "transparent"
                    border.width: 3
                    border.color: row.down ? Qt.tint(Config.mainColor, Config.currentLineColor)
                                           : Config.mainColor
                }

                // The stack's edge, over the ring.
                Rectangle {
                    x: 8
                    y: -4
                    width: parent.width - 16
                    height: 4
                    topLeftRadius: 3
                    topRightRadius: 3
                    color: Config.ash500
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3

                Label {
                    Layout.fillWidth: true
                    text: row.name
                    color: NameText.color
                    font: NameText.font
                    elide: Text.ElideRight
                }

                Label {
                    Layout.fillWidth: true
                    text: root.feed.playlistSummary(row.count, row.durationMs)
                    color: DetailText.color
                    font: DetailText.font
                    elide: Text.ElideRight
                }
            }

            AbstractButton {
                id: more

                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
                Layout.rightMargin: -8
                Accessible.name: qsTr("More")
                onClicked: {
                    menu.row = row.index
                    menu.name = row.name
                    menu.popup(more, 0, more.height)
                }

                HomeTileMenu {
                    anchors.centerIn: parent
                    plain: true
                }
            }
        }
    }

    // One menu for every row: the list may recycle a row while it is open.
    SmoothMenu {
        id: menu

        property int row: -1
        property string name
        // A held thing's menu (DrawContextMenu), and its margins.
        readonly property DrawItemMenu look: DrawItemMenu {}

        draw: menu.look
        margins: menu.look.margins

        MenuItem {
            text: qsTr("Play")
            onTriggered: root.chosen(menu.row)
        }
        MenuItem {
            text: qsTr("Open")
            onTriggered: root.opened(menu.row)
        }
        MenuItem {
            text: qsTr("Rename")
            onTriggered: rename.open()
        }
        MenuItem {
            // The last one stays (PlaylistLibrary::close refuses it).
            enabled: root.library.count > 1
            text: qsTr("Close")
            onTriggered: confirm.open()
        }
    }

    RenameDialog {
        id: rename

        name: menu.name
        onRenamed: (name) => root.library.rename(menu.row, name)
    }

    ConfirmDialog {
        id: confirm

        question: qsTr("Close \"%1\"? Its files stay where they are.").arg(menu.name)
        confirmText: qsTr("Close")
        onConfirmed: root.library.close(menu.row)
    }

    footer: AbstractButton {
        id: newRow

        width: root.width
        implicitHeight: 88
        leftPadding: 16
        rightPadding: 16
        topPadding: 10
        bottomPadding: 10
        Accessible.name: qsTr("New playlist")
        // Added at the end and shown; the home screen stays.
        onClicked: root.library.show(root.library.create())

        background: Rectangle {
            color: newRow.down ? Config.currentLineColor : "transparent"
        }

        contentItem: RowLayout {
            spacing: 16

            Item {
                Layout.preferredWidth: 120
                Layout.preferredHeight: 68

                Shape {
                    anchors.fill: parent

                    ShapePath {
                        strokeColor: Config.ash500
                        strokeWidth: 1
                        strokeStyle: ShapePath.DashLine
                        dashPattern: [3, 3]
                        fillColor: "transparent"

                        PathRectangle {
                            x: 0.5
                            y: 0.5
                            width: 119
                            height: 67
                            radius: 6
                        }
                    }
                }

                Icon {
                    anchors.centerIn: parent
                    source: "../icons/plus.svg"
                    size: 28
                    tint: Config.highlightColor
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("New playlist")
                color: NameText.color
                font: NameText.font
                elide: Text.ElideRight
            }
        }
    }
}
