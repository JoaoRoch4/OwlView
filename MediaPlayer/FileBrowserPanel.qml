// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import QtQuick.Layouts
import MediaControls
import Config
import io.qt.filenameprovider

// The in-app file browser, in place of Android's pickers (slow to open): the
// phone's folders and the files the app opens, from FileBrowser (C++), in a
// TreeView as in Qt's File System Explorer example (FileSystemView.qml, its
// folder icons colored the same way). A tap opens a folder in place or plays
// a file; "+" adds a file or a whole folder to the playlist; holding a folder
// shows it alone, holding a video's thumbnail previews its scenes. A second
// tab saves links (DownloadsView, DownloadManager). Translucent like the
// playlist panel, it slides in from the left edge, as a drawer (the playback
// bar's ☰ button).
Rectangle {
    id: root

    required property ScenePreview preview
    // The page link playing and its name (PlayerSession), for the Downloads
    // tab.
    property url playingLink
    property string playingLinkName
    property bool open: false
    // 0 shown, 1 out of the screen.
    property real slideOut: open ? 0 : 1
    readonly property bool landscape: parent ? parent.width > parent.height : false

    // A file to play now.
    signal fileChosen(url file)
    // A file or a folder to add to the playlist.
    signal addChosen(url path)
    // "URL": a link to open instead.
    signal urlRequested()

    width: !parent ? 0 : landscape ? Math.max(360, parent.width * 0.5)
                                   : Math.round(parent.width * 0.9)
    height: parent ? parent.height : 0
    x: -width * slideOut
    visible: slideOut < 1
    radius: 16
    topLeftRadius: 0
    bottomLeftRadius: 0
    // Nearly opaque: a full-height drawer over the playback bar.
    color: Qt.rgba(0.07, 0.07, 0.09, 0.94)

    Behavior on slideOut {
        NumberAnimation {
            duration: 250
            easing.type: Easing.OutCubic
        }
    }

    // Taps on the panel stay on it, away from the video below.
    MouseArea {
        anchors.fill: root
        preventStealing: true
    }

    FileBrowser {
        id: browser
    }

    // Lives with the panel, so downloads go on while it is closed.
    DownloadManager {
        id: downloadManager
    }

    ColumnLayout {
        anchors.fill: root
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            ToolButton {
                text: "←"
                font.pixelSize: 24
                Material.foreground: "white"
                onClicked: root.open = false
            }

            ToolButton {
                visible: tabs.currentIndex === 0
                text: "↑"
                font.pixelSize: 22
                enabled: browser.canGoUp
                Material.foreground: "white"
                onClicked: browser.goUp()
            }

            Item {
                Layout.fillWidth: true
            }

            ToolButton {
                visible: tabs.currentIndex === 0
                text: qsTr("URL")
                font.pixelSize: 14
                Material.foreground: "white"
                onClicked: root.urlRequested()
            }

            // The order of the files (FileBrowser::sortBy, kept for the next
            // run); folders come first.
            CustomButton {
                visible: browser.hasAccess && tabs.currentIndex === 0
                icon.source: ControlImages.iconSource("Sort_Icon")
                onClicked: sortMenu.popup()

                Menu {
                    id: sortMenu

                    MenuItem {
                        text: qsTr("Name, A to Z")
                        onTriggered: browser.sortBy(FileBrowser.ByName, true)
                    }
                    MenuItem {
                        text: qsTr("Name, Z to A")
                        onTriggered: browser.sortBy(FileBrowser.ByName, false)
                    }
                    MenuItem {
                        text: qsTr("Newest first")
                        onTriggered: browser.sortBy(FileBrowser.ByDate, false)
                    }
                    MenuItem {
                        text: qsTr("Oldest first")
                        onTriggered: browser.sortBy(FileBrowser.ByDate, true)
                    }
                    MenuItem {
                        text: qsTr("Largest first")
                        onTriggered: browser.sortBy(FileBrowser.BySize, false)
                    }
                    MenuItem {
                        text: qsTr("Smallest first")
                        onTriggered: browser.sortBy(FileBrowser.BySize, true)
                    }
                }
            }

            // The whole folder on show goes to the playlist.
            CustomButton {
                visible: browser.hasAccess && tabs.currentIndex === 0
                icon.source: ControlImages.iconSource("Add_folder")
                onClicked: root.addChosen(browser.folderUrl)
            }

            // The downloads that are over leave the list (not their files).
            CustomButton {
                visible: tabs.currentIndex === 1 && downloadManager.hasFinished
                icon.source: ControlImages.iconSource("Trash_Icon")
                onClicked: downloadManager.clearFinished()
            }
        }

        TabBar {
            id: tabs

            Layout.fillWidth: true
            // The current tab white, the other grey, over the panel's color.
            Material.background: "transparent"
            Material.accent: "white"
            Material.foreground: "#9a9a9a"

            TabButton {
                text: qsTr("Files")
            }
            TabButton {
                text: downloadManager.active > 0 ? qsTr("Downloads (%1)").arg(downloadManager.active)
                                           : qsTr("Downloads")
            }
        }

        // Until "All files access" is on (Android).
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !browser.hasAccess
            spacing: 16

            Item {
                Layout.fillHeight: true
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("To show your videos, music and pictures, the app needs access to all files. Android opens the switch for it.")
                color: "white"
                font.pixelSize: 16
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
            }

            Button {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Allow access")
                highlighted: true
                onClicked: browser.requestAccess()
            }

            Item {
                Layout.fillHeight: true
            }
        }

        // Once there is access: the files, or the downloads.
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: browser.hasAccess
            currentIndex: tabs.currentIndex

            // Files.
            ColumnLayout {
                spacing: 8

                // The folder on show, on a line of its own: the header's
                // buttons left it no room on a phone.
                Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: 8
                    text: browser.folderName
                    color: "white"
                    font.pixelSize: 20
                    font.bold: true
                    elide: Text.ElideMiddle
                }

                // The storage and its usual folders.
                ListView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 36
                    orientation: ListView.Horizontal
                    spacing: 6
                    clip: true
                    model: browser.places

                    delegate: Button {
                        required property var modelData

                        height: 36
                        topInset: 0
                        bottomInset: 0
                        flat: true
                        text: modelData.name
                        font.pixelSize: 14
                        Material.foreground: "white"
                        onClicked: browser.openFolder(modelData.path)
                    }
                }

                // The files whose name holds the text; folders stay, to look
                // inside.
                SearchField {
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search the files")
                    onTextChanged: browser.search = text
                }

                TreeView {
                    id: tree

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: browser
                    rootIndex: browser.rootIndex
                    boundsBehavior: Flickable.StopAtBounds

                    delegate: Item {
                        id: entry

                        required property TreeView treeView
                        required property bool expanded
                        required property int depth
                        required property int row
                        required property url url
                        required property string kind
                        required property url thumbnail
                        required property string fileName
                        readonly property bool folder: kind === "folder"

                        implicitWidth: tree.width
                        implicitHeight: 64

                        TapHandler {
                            // A hold is not a tap: it shows a folder alone, or (on a
                            // video's thumbnail) previews its scenes.
                            longPressThreshold: 0.2
                            onTapped: {
                                if (entry.folder) {
                                    entry.treeView.toggleExpanded(entry.row)
                                } else {
                                    root.fileChosen(entry.url)
                                }
                            }
                            onLongPressed: {
                                if (entry.folder) {
                                    browser.openFolderAt(entry.treeView.index(entry.row, 0))
                                }
                            }
                        }

                        RowLayout {
                            anchors.fill: entry
                            anchors.leftMargin: 4 + entry.depth * 20
                            anchors.rightMargin: 4
                            spacing: 10

                            Item {
                                Layout.preferredWidth: 96
                                Layout.preferredHeight: 54

                                Image {
                                    id: folderIcon

                                    anchors.centerIn: parent
                                    visible: false
                                    source: entry.expanded ? "icons/folder_open.svg" : "icons/folder_closed.svg"
                                    sourceSize.width: 40
                                    sourceSize.height: 40
                                }

                                // The example's way: its icons are drawn in currentColor,
                                // colored here.
                                MultiEffect {
                                    anchors.fill: folderIcon
                                    source: folderIcon
                                    visible: entry.folder
                                    colorization: 1.0
                                    brightness: 1.0
                                    colorizationColor: entry.expanded ? "white" : Config.highlightColor
                                }

                                SceneThumbnail {
                                    anchors.fill: parent
                                    visible: !entry.folder
                                    source: entry.url
                                    thumbnail: entry.thumbnail
                                    preview: root.preview
                                    icon: Images.iconSource(entry.kind === "audio" ? "Music_Icon" : "Movie_Icon")
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                text: entry.fileName
                                color: "white"
                                font.pixelSize: 15
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                            }

                            ToolButton {
                                text: "+"
                                font.pixelSize: 22
                                Material.foreground: "white"
                                onClicked: root.addChosen(entry.url)
                            }
                        }
                    }
                }
            }

            DownloadsView {
                downloads: downloadManager
                playingLink: root.playingLink
                playingLinkName: root.playingLinkName
                onFileChosen: file => root.fileChosen(file)
                onAddChosen: file => root.addChosen(file)
            }
        }
    }
}
