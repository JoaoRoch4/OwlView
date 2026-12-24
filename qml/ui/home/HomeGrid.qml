// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// Home screen tiles in columns under a top line (HomeListBar: the title, the
// order and the tile size): For you's every medium, an open folder's files or
// what the search found, as many across as the view says (HomeScreen), or
// lines (lines: the List view). It grows as it is scrolled (the user's
// "scroll infinito", 2026-10-25): the stream shows a page at a time, and the
// next comes when a screen or less is left below. lead goes above the top
// line (For you's rows).
GridView {
    id: root

    required property HomeFeed feed
    required property HomeStream stream
    property int columns: 2
    // The List view: a line each (HomeLine), columns of them.
    property bool lines: false
    // The Square view: square cells, the pictures cropped, no names.
    property bool square: false
    property string title
    // Shown while there are none ("Nothing matches").
    property string emptyText
    // What goes above the top line, if anything.
    property Component lead: null

    readonly property real tileWidth: cellWidth - 12

    // The scenes a held video's picture shows (Main.qml's ScenePreview).
    property ScenePreview preview: null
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

    ScrollBar.vertical: ListScrollBar {}

    // Back to where it was (Back, HomeScreen.reopen).
    function scrollTo(y: real): void {
        scrollGoal.go(y)
    }

    ScrollGoal {
        id: scrollGoal

        view: root
        stream: root.stream
    }

    ScrollEnds {
        objectName: "scrollEnds"
        view: root
        backdrop: root.contentItem
        off: root.feed.bare
        onToTop: scrollTop.run()
        onToEnd: scrollGoal.goToEnd()
    }

    topMargin: root.topInset

    signal chosen(url source)
    // Held: the item menu, for source (named name), at (x, y) of item.
    signal held(url source, string name, Item item, real x, real y)

    // The next page once a screen or less is left below, and at once while
    // the pages shown don't fill the view.
    function more(): void {
        if (root.stream.hasMore && root.contentY + 2 * root.height >= root.contentHeight)
            root.stream.more()
    }

    model: root.stream
    clip: true  // Scrolled, its tiles stay under the home screen's top bar.
    // Each cell keeps the 12 dp between columns on its right, so the last
    // one's reaches into the right margin.
    leftMargin: 16
    rightMargin: 4
    bottomMargin: 24
    cellWidth: Math.floor((width - 20) / columns)
    cellHeight: root.lines ? 56
              : root.square ? cellWidth
                            : Config.homeTileHeight(tileWidth, 13) + 16
    // Config.listScreensKept screens each way: their tiles are made (their
    // pictures load a third of a screen ahead) and kept.
    cacheBuffer: height * Config.listScreensKept
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity
    onContentYChanged: {
        root.more()
        root.scrolled(contentY - originY)
    }
    onContentHeightChanged: root.more()

    // At the left margin, as the tiles: 16 dp each side.
    header: Column {
        width: root.width - 32
        topPadding: 4
        bottomPadding: 12
        spacing: 12

        // The whole width (For you's rows scroll to the edges).
        Loader {
            x: -16
            width: root.width
            active: root.lead !== null
            sourceComponent: root.lead
        }

        HomeListBar {
            width: parent.width
            title: root.title
        }

        Label {
            visible: root.stream.total === 0 && root.emptyText !== ""
            width: parent.width
            topPadding: 36
            bottomPadding: 48
            horizontalAlignment: Text.AlignHCenter
            text: root.emptyText
            color: HintText.color
            font: HintText.font
        }
    }

    delegate: Item {
        id: cell

        required property homeItem item

        width: root.cellWidth
        height: root.cellHeight

        // One of the two, never both: a GridView makes many cells.
        Loader {
            width: root.tileWidth
            sourceComponent: root.lines ? line : tile
        }

        Component {
            id: tile

            HomeTile {
                id: gridTile

                width: root.tileWidth
                item: cell.item
                nameSize: 13
                square: root.square
                bare: root.feed.bare
                preview: root.preview
                onTapped: root.chosen(cell.item.source)
                onHeld: (x, y) => root.held(cell.item.source, cell.item.name, gridTile, x, y)
            }
        }

        Component {
            id: line

            HomeLine {
                id: gridLine

                width: root.tileWidth
                item: cell.item
                onTapped: root.chosen(cell.item.source)
                onHeld: (x, y) => root.held(cell.item.source, cell.item.name, gridLine, x, y)
            }
        }
    }
}
