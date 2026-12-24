// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The home screen's Masonry view (the user's request, 2026-10-25: "igual do
// img board"): the Image Board Helper's feed of whole images in columns at
// least 140 dp wide (two on the phone upright, more on its side) with 6 dp
// between them and none at the sides (the user, 2026-12-16: "faz as imagens
// irem de uma ponta a outra, tanto na vertical quanto na horizontal, sem
// barra na lateral"), laid out by MasonryLayout (C++), which hands over only
// the tiles near the screen. The same top as HomeGrid (lead, then the top line),
// and endless too: the next page once a screen or less is left below.
Flickable {
    id: root

    required property HomeFeed feed
    required property HomeStream stream
    property string title
    property string emptyText
    property Component lead: null
    // The columns' least width: the IBH's feed fits as many as it can.
    property real minColumnWidth: 140
    // Exactly this many columns, whole pictures as wide as their column
    // (HomeFeed.masonryColumns, the count chosen in the view menu); 0: as
    // many as fit. One column shows images at full resolution, and the
    // feed's buttons (FeedNav).
    property int fixedColumns: 0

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
        off: layout.columns === 1 || root.feed.bare
        onToTop: scrollTop.run()
        onToEnd: scrollGoal.goToEnd()
    }

    topMargin: root.topInset

    signal chosen(url source)
    // Held: the item menu, for source (named name), at (x, y) of item.
    signal held(url source, string name, Item item, real x, real y)

    // The view's top edge (under the floating top line) moved to the start
    // of the next (1) or previous (-1) post, at once: smooth past a long
    // comic would take ages (the Image Board Helper's jumpPost).
    function jump(direction: int): void {
        const start = layout.postStart(root.contentY + root.topInset - top.height, direction)
        if (start >= 0)
            root.contentY = Math.min(top.height + start - root.topInset, root.lastY())
    }

    // The furthest the content scrolls.
    function lastY(): real {
        return Math.max(-root.topInset, root.contentHeight - root.height)
    }

    // The next page once a screen or less is left below, and at once while
    // the pages shown don't fill the view.
    function more(): void {
        if (root.stream.hasMore && root.contentY + 2 * root.height >= root.contentHeight)
            root.stream.more()
    }

    clip: true  // Scrolled, its tiles stay under the home screen's top bar.
    contentWidth: width
    contentHeight: top.height + layout.contentHeight + 24
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity
    onContentYChanged: {
        root.more()
        root.scrolled(contentY - originY)
    }
    onContentHeightChanged: root.more()

    MasonryLayout {
        id: layout

        model: root.stream
        width: root.width
        minColumnWidth: root.minColumnWidth
        fixedColumns: root.fixedColumns
        gap: 6
        viewportY: root.contentY - top.height
        viewportHeight: root.height
    }

    Column {
        id: top

        x: 16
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

    Item {
        y: top.height
        width: layout.width
        height: layout.contentHeight

        Repeater {
            model: layout

            delegate: HomeMasonryTile {
                id: tile

                objectName: "masonryTile"

                required property real tileX
                required property real tileY
                required property real tileWidth
                required property real tileHeight

                x: tileX
                y: tileY
                width: tileWidth
                height: tileHeight
                showName: root.feed.names
                bare: root.feed.bare
                original: layout.columns === 1
                preview: root.preview
                onTapped: root.chosen(tile.item.source)
                onHeld: (x, y) => root.held(tile.item.source, tile.item.name, tile, x, y)
            }
        }
    }

    // Over the list, not in it: the Flickable's own child, beside its
    // content (which the glass blurs).
    // The eye (HomeFeed.bare) hides it too: only the pictures (the user,
    // 2026-12-18: "faz aqueles controles desaparecerem também quando você
    // clica no botão do olho").
    FeedNav {
        objectName: "feedNav"
        parent: root
        visible: layout.columns === 1 && root.stream.total > 0 && !root.feed.bare
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        backdrop: root.contentItem
        onToTop: root.contentY = -root.topInset
        onPrevious: root.jump(-1)
        onNext: root.jump(1)
        onToEnd: root.contentY = root.lastY()
    }
}
