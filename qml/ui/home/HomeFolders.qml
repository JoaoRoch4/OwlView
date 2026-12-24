// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The home screen's Folders (README §0): the folders holding media, from
// HomeFeed (folderList), each with how many it holds and NEW when one is
// unseen; then "Browse storage". A tap opens a folder in place (HomeScreen
// shows its files). Its top line has the order and the size (the user's
// request, 2026-10-25): Masonry big rows, Double the usual, List compact;
// the list grows a page at a time as it is scrolled.
ListView {
    id: root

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
        stream: root.stream
    }
    readonly property HomeStream stream: root.feed.folderList
    readonly property bool bigRows: root.feed.masonry
    readonly property int rowHeight: root.bigRows ? 88
                                   : root.feed.view === TileLayout.List ? 48 : 64
    readonly property int iconSize: root.bigRows ? 52
                                  : root.feed.view === TileLayout.List ? 28 : 36

    signal opened(homeFolder folder)
    signal browse()
    // Held: the item menu, for the folder at url (named name), at (x, y) of
    // item.
    signal held(url source, string name, Item item, real x, real y)

    // The next page once a screen or less is left below.
    function more(): void {
        if (root.stream.hasMore && root.contentY + 2 * root.height >= root.contentHeight)
            root.stream.more()
    }

    model: root.stream
    clip: true  // Scrolled, its rows stay under the home screen's top bar.
    topMargin: 4 + root.topInset
    bottomMargin: 24
    // Made and kept that far; the pictures load a third of a screen ahead
    // (SceneThumbnail).
    cacheBuffer: height * Config.listScreensKept
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity
    onContentYChanged: {
        root.more()
        root.scrolled(contentY - originY)
    }
    onContentHeightChanged: root.more()

    header: Item {
        width: root.width
        height: bar.implicitHeight + 16

        HomeListBar {
            id: bar

            x: 16
            width: root.width - 32
            anchors.verticalCenter: parent.verticalCenter
            title: root.stream.total === 1 ? qsTr("1 folder")
                                           : qsTr("%1 folders").arg(root.stream.total)
        }
    }

    delegate: AbstractButton {
        id: row

        required property homeFolder folder

        objectName: "folderRow"
        width: root.width
        implicitHeight: root.rowHeight
        leftPadding: 16
        rightPadding: 16
        Accessible.name: row.folder.name
        onClicked: root.opened(row.folder)
        // With a handler, a hold no longer ends in clicked.
        onPressAndHold: root.held(row.folder.url, row.folder.name, row, row.pressX, row.pressY)

        background: Rectangle {
            color: row.down ? Config.currentLineColor : "transparent"
        }

        contentItem: RowLayout {
            spacing: 16

            Icon {
                size: root.iconSize
                source: "../icons/" + FolderIcons.nameOf(row.folder.name, false) + ".svg"
                tint: Config.highlightColor
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    // As wide as its name, narrower (elided) only when the
                    // row is: the spacer after it takes what is left (with
                    // both filling, they split the row and names were cut
                    // with room to spare).
                    Layout.preferredWidth: implicitWidth
                    Layout.minimumWidth: 0
                    Layout.alignment: Qt.AlignBaseline
                    text: row.folder.name
                    color: NameText.color
                    font: NameText.font
                    elide: Text.ElideRight
                }

                Label {
                    Layout.alignment: Qt.AlignBaseline
                    text: String(row.folder.count)
                    color: DetailText.color
                    font: DetailText.font
                }

                NewBadge {
                    visible: row.folder.isNew
                }

                Item {
                    Layout.fillWidth: true
                }
            }

            // The item menu, as the tiles' ⋮ (a hold opens it too).
            AbstractButton {
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
                Layout.rightMargin: -8
                Accessible.name: qsTr("More")
                onClicked: root.held(row.folder.url, row.folder.name, row, row.width - 28,
                                     row.height / 2)

                HomeTileMenu {
                    anchors.centerIn: parent
                    plain: true
                }
            }
        }
    }

    footer: HomeBrowseRow {
        width: root.width
        onClicked: root.browse()
    }
}
