// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// Where a video reduced to 1080p goes (ReduceManager), asked each time: when
// a video too heavy for the hardware decoder opens (offer(), with "Play it as
// it is", which isn't asked again for that file), or from the item menu
// (ask(), with Cancel). Dark like the panels, at most the window's width less
// a margin.
AppDialog {
    id: root

    required property ReduceManager reducer

    // The video asked about, its name, and what it is ("3840 × 2160, 60 fps").
    property url source
    property string name
    property string summary
    // It just opened (offer()) or was just downloaded (offerDownloaded()),
    // rather than the item menu (ask()).
    property bool justOpened: false
    property bool downloaded: false
    // Where the copy may go: the one picked in the settings, or all that can
    // be done for this file (ReduceManager::choicesFor).
    readonly property list<int> choices: root.reducer.choicesFor(root.source)

    function offer(source: url, name: string, summary: string) {
        root.source = source
        root.name = name
        root.summary = summary
        root.justOpened = true
        root.downloaded = false
        root.open()
    }

    function offerDownloaded(source: url, name: string, summary: string) {
        root.offer(source, name, summary)
        root.downloaded = true
    }

    function ask(source: url, name: string) {
        root.source = source
        root.name = name
        root.summary = ""
        root.justOpened = false
        root.downloaded = false
        root.open()
    }

    // queued(waiting): after a pick, whether others were in line (the
    // toast says so).
    signal queued(bool waiting)

    function choose(destination: int) {
        const waiting = root.reducer.active > 0
        root.reducer.reduce(root.source, destination)
        root.close()
        root.queued(waiting)
    }


    // README §12: a pill, 40 dp at least, the text wrapping.
    component Choice: AbstractButton {
        id: choice

        Layout.fillWidth: true
        implicitHeight: Math.max(40, label.implicitHeight + 16)
        leftPadding: 12
        rightPadding: 12
        font: BodyText.font

        background: Rectangle {
            radius: 20
            color: choice.down ? Config.pressedColor
                 : choice.hovered ? Config.currentLineColor : "transparent"
        }

        contentItem: Label {
            id: label

            text: choice.text
            color: Config.secondaryColor
            font: choice.font
            lineHeight: 1.3
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: 8

        Label {
            Layout.fillWidth: true
            text: root.downloaded
                  ? qsTr("Downloaded, but too heavy for the hardware decoder")
                  : root.justOpened ? qsTr("Too heavy for the hardware decoder")
                                    : qsTr("Reduce to 1080p")
            font: TitleText.font
            lineHeight: 1.3
            color: TitleText.color
            wrapMode: Text.Wrap
        }

        Label {
            Layout.fillWidth: true
            Layout.bottomMargin: 4
            text: root.justOpened
                  ? qsTr("“%1” is %2. The phone decodes up to 1080p60 in "
                         + "hardware, so this one plays on the CPU and may "
                         + "stutter. Make a 1080p copy, up to 60 fps? It takes "
                         + "longer than the video lasts; the Conversions tab "
                         + "shows how long.")
                    .arg(FileNames.shown(root.name)).arg(root.summary)
                  : qsTr("A 1080p copy of “%1”, up to 60 fps. It takes longer "
                         + "than the video lasts; the Conversions tab shows how "
                         + "long.")
                    .arg(FileNames.shown(root.name))
            color: SecondaryText.color
            font: SecondaryText.font
            lineHeight: 1.45
            wrapMode: Text.Wrap
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Where should the copy go?")
            color: SmallText.color
            font: SmallText.font
        }

        // A content:// file (another app's) has no folder: only the own one.
        Choice {
            visible: root.choices.includes(ReduceManager.Beside)
            text: qsTr("Beside the original, as “… [1080p].mp4”")
            onClicked: root.choose(ReduceManager.Beside)
        }

        Choice {
            visible: root.choices.includes(ReduceManager.Replace)
            text: qsTr("In place of the original (it goes to the trash)")
            onClicked: root.choose(ReduceManager.Replace)
        }

        Choice {
            visible: root.choices.includes(ReduceManager.OwnFolder)
            text: qsTr("In %1").arg(root.reducer.folderName)
            onClicked: root.choose(ReduceManager.OwnFolder)
        }

        DialogButton {
            Layout.alignment: Qt.AlignRight
            text: root.downloaded ? qsTr("Keep it as it is")
                  : root.justOpened ? qsTr("Play it as it is") : qsTr("Cancel")
            onClicked: {
                if (root.justOpened) {
                    root.reducer.decline(root.source)
                }
                root.close()
            }
        }
    }
}
