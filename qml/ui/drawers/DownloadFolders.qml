// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// Settings' Downloads section, under the quality (the user's request of
// 2026-11-18): where videos (and GIFs) and pictures are saved, the
// DownloadManager's folders (the storage's Movies and Pictures until others
// are picked). A tap on a row opens Android's folder picker for it
// (chooseFolder); a folder off the phone's own storage is refused, said
// under the rows until the next tap. Named for the screen tests:
// folderVideos, folderPictures, folderRefused.
ColumnLayout {
    id: root

    required property DownloadManager downloads
    // The last folder picked was refused.
    property bool refused: false

    function choose(kind: int): void {
        root.refused = false
        root.downloads.chooseFolder(kind)
    }

    spacing: 2

    Connections {
        target: root.downloads

        function onFolderRefused(): void {
            root.refused = true
        }
    }

    DownloadFolderRow {
        objectName: "folderVideos"
        Layout.fillWidth: true
        label: qsTr("Videos and GIFs")
        folderName: root.downloads.videoFolderName
        folderPath: root.downloads.videoFolder
        onClicked: root.choose(DownloadManager.Videos)
    }

    DownloadFolderRow {
        objectName: "folderPictures"
        Layout.fillWidth: true
        label: qsTr("Pictures")
        folderName: root.downloads.pictureFolderName
        folderPath: root.downloads.pictureFolder
        onClicked: root.choose(DownloadManager.Pictures)
    }

    Label {
        objectName: "folderRefused"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        visible: root.refused
        text: qsTr("Pick a folder in the phone's own storage.")
        color: DetailText.errorColor
        font: DetailText.font
        wrapMode: Text.Wrap
    }

    // A folder's row, as a settings row (SettingsToggle's look): its label
    // and path on the left, its name and › on the right.
    component DownloadFolderRow: AbstractButton {
        id: row

        property string label
        property string folderName
        property string folderPath

        implicitHeight: Math.max(48, texts.implicitHeight + 8)
        leftPadding: 4
        rightPadding: 4
        // What the screen tests read: the label and the folder's name.
        text: row.label + " · " + row.folderName
        Accessible.name: row.text

        background: Rectangle {
            radius: 6
            color: row.down ? Config.currentLineColor : "transparent"
        }
        contentItem: RowLayout {
            spacing: 8

            ColumnLayout {
                id: texts

                Layout.fillWidth: true
                spacing: 0

                Label {
                    Layout.fillWidth: true
                    text: row.label
                    color: BodyText.color
                    font: BodyText.font
                    elide: Text.ElideRight
                }

                Label {
                    Layout.fillWidth: true
                    text: row.folderPath
                    color: CaptionText.color
                    font: CaptionText.font
                    elide: Text.ElideMiddle
                }
            }

            Label {
                text: row.folderName + "  ›"
                color: SmallText.highlightColor
                font: SmallText.font
            }
        }
    }
}
