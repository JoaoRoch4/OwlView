// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// The home screen's order (HomeFeed.sortBy, kept for the next run), as the
// file browser's menu: for the side rail and the lists' top bars
// (HomeListBar).
SmoothMenu {
    id: root

    required property HomeFeed feed

    MenuItem {
        text: qsTr("Name, A to Z")
        checkable: true
        checked: root.feed.sortKey === HomeFeed.ByName && root.feed.ascending
        onTriggered: root.feed.sortBy(HomeFeed.ByName, true)
    }
    MenuItem {
        text: qsTr("Name, Z to A")
        checkable: true
        checked: root.feed.sortKey === HomeFeed.ByName && !root.feed.ascending
        onTriggered: root.feed.sortBy(HomeFeed.ByName, false)
    }
    MenuItem {
        text: qsTr("Newest first")
        checkable: true
        checked: root.feed.sortKey === HomeFeed.ByDate && !root.feed.ascending
        onTriggered: root.feed.sortBy(HomeFeed.ByDate, false)
    }
    MenuItem {
        text: qsTr("Oldest first")
        checkable: true
        checked: root.feed.sortKey === HomeFeed.ByDate && root.feed.ascending
        onTriggered: root.feed.sortBy(HomeFeed.ByDate, true)
    }
    MenuItem {
        text: qsTr("Largest first")
        checkable: true
        checked: root.feed.sortKey === HomeFeed.BySize && !root.feed.ascending
        onTriggered: root.feed.sortBy(HomeFeed.BySize, false)
    }
    MenuItem {
        text: qsTr("Smallest first")
        checkable: true
        checked: root.feed.sortKey === HomeFeed.BySize && root.feed.ascending
        onTriggered: root.feed.sortBy(HomeFeed.BySize, true)
    }
    MenuItem {
        text: qsTr("Type, A to Z")
        checkable: true
        checked: root.feed.sortKey === HomeFeed.ByType && root.feed.ascending
        onTriggered: root.feed.sortBy(HomeFeed.ByType, true)
    }
    MenuItem {
        text: qsTr("Type, Z to A")
        checkable: true
        checked: root.feed.sortKey === HomeFeed.ByType && !root.feed.ascending
        onTriggered: root.feed.sortBy(HomeFeed.ByType, false)
    }
    // A random order, new at each tap.
    MenuItem {
        text: qsTr("Scramble")
        checkable: true
        checked: root.feed.sortKey === HomeFeed.Scrambled
        onTriggered: root.feed.sortBy(HomeFeed.Scrambled, true)
    }
}
