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
// shows it alone, holding a video's thumbnail previews its scenes. Translucent
// like the playlist panel, it slides in from the left edge, as a drawer (the
// playback bar's ☰ button).
Rectangle {
    id: root

    required property ScenePreview preview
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
    color: Qt.rgba(0.07, 0.07, 0.09, 0.85)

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
                text: "↑"
                font.pixelSize: 22
                enabled: browser.canGoUp
                Material.foreground: "white"
                onClicked: browser.goUp()
            }

            Label {
                Layout.fillWidth: true
                text: browser.folderName
                color: "white"
                font.pixelSize: 20
                elide: Text.ElideMiddle
            }

            ToolButton {
                text: qsTr("URL")
                font.pixelSize: 14
                Material.foreground: "white"
                onClicked: root.urlRequested()
            }

            // The whole folder on show goes to the playlist.
            CustomButton {
                visible: browser.hasAccess
                icon.source: ControlImages.iconSource("Add_folder")
                onClicked: root.addChosen(browser.folderUrl)
            }
        }

        // The storage and its usual folders.
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            visible: browser.hasAccess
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

        TreeView {
            id: tree

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: browser.hasAccess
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
}
