// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// Settings → Files' tags (the user's requests of 2026-12-14): a folder of
// the user's, or the whole storage, walked every level down (TagScan's
// scanFolder()): the tags inside each file, then rule34's API with the key;
// and Redo all, which starts over with a new media.db (the old one kept as
// media.db.bak). A tap on the folder's row opens Android's folder picker; a
// folder off the phone's own storage is refused, said under it. The Image
// Board Helper's Fetch tags stays in its section, on the index's files.
// Named for the screen tests (tests/tst_ui_tagscansettings): tagFolderRow,
// tagFolderRefused, deepScanStatus, deepScanNoKey, deepScanButton,
// redoAllButton, redoAllDialog (its buttons redoAllDialogNo and
// redoAllDialogYes).
ColumnLayout {
    id: root

    // The last folder picked was refused.
    property bool refused: false

    spacing: 4

    Connections {
        target: TagScan

        function onFolderRefused(): void {
            root.refused = true
        }
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.topMargin: 12
        text: qsTr("Tags")
        color: CaptionText.color
        font: CaptionText.font
    }

    // The folder, as a settings row (DownloadFolders' look): its label and
    // path on the left, its name and › on the right.
    AbstractButton {
        id: folderRow

        objectName: "tagFolderRow"
        Layout.fillWidth: true
        implicitHeight: Math.max(48, texts.implicitHeight + 8)
        leftPadding: 4
        rightPadding: 4
        // What the screen tests read: the folder's name.
        text: TagScan.folderName !== "" ? TagScan.folderName : qsTr("Whole storage")
        Accessible.name: qsTr("Folder") + " · " + folderRow.text
        onClicked: {
            root.refused = false
            TagScan.chooseFolder()
        }

        background: Rectangle {
            radius: 6
            color: folderRow.down ? Config.currentLineColor : "transparent"
        }
        contentItem: RowLayout {
            spacing: 8

            ColumnLayout {
                id: texts

                Layout.fillWidth: true
                spacing: 0

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Folder")
                    color: BodyText.color
                    font: BodyText.font
                    elide: Text.ElideRight
                }

                Label {
                    Layout.fillWidth: true
                    visible: TagScan.folder !== ""
                    text: TagScan.folder
                    color: CaptionText.color
                    font: CaptionText.font
                    elide: Text.ElideMiddle
                }
            }

            Label {
                text: folderRow.text + "  ›"
                color: SmallText.highlightColor
                font: SmallText.font
            }
        }
    }

    Label {
        objectName: "tagFolderRefused"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        visible: root.refused
        text: qsTr("Pick a folder in the phone's own storage.")
        color: DetailText.errorColor
        font: DetailText.font
        wrapMode: Text.Wrap
    }

    Label {
        objectName: "deepScanStatus"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        text: TagScan.running || TagScan.total > 0
              ? qsTr("%1 of %2 files · %3 tagged").arg(TagScan.checked).arg(TagScan.total).arg(TagScan.tagged)
              : qsTr("Every file in the folder, every level down: the tags inside it, then rule34's API.")
        textFormat: Text.PlainText
        color: CaptionText.color
        font: CaptionText.font
        wrapMode: Text.Wrap
    }

    Label {
        objectName: "deepScanNoKey"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        visible: !TagScan.hasKey
        text: qsTr("No rule34 key: only the tags inside the files")
        textFormat: Text.PlainText
        color: CaptionText.color
        font: CaptionText.font
        wrapMode: Text.Wrap
    }

    RowLayout {
        Layout.leftMargin: 4
        spacing: 8

        DialogButton {
            objectName: "deepScanButton"
            text: TagScan.running ? qsTr("Stop") : qsTr("Fetch tags")
            kind: "primary"
            onClicked: {
                if (TagScan.running)
                    TagScan.stop()
                else
                    TagScan.scanFolder()
            }
        }

        DialogButton {
            objectName: "redoAllButton"
            text: qsTr("Redo all")
            onClicked: redoAllDialog.open()
        }
    }

    // The old database is kept, so the action can be undone by hand: grey.
    ConfirmDialog {
        id: redoAllDialog

        objectName: "redoAllDialog"
        question: qsTr("Start over with a new database? The old one is kept as media.db.bak.")
        confirmText: qsTr("Redo all")
        danger: false
        onConfirmed: TagScan.redoAll()
    }
}
