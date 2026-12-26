// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The one info window (the prototype the user approved, 2026-12-08): what a
// file holds, read by InfoReader (C++) off the GUI thread and already
// worded. A header (the title, a line of facts, the format chips), then the
// sections: each closes to a one-line peek, and a tap on a row copies it. A
// tap on a tag searches for it; a hold picks it, then taps pick more, and the
// foot searches for them all (the user, 2026-12-24: "quando você clicar nas
// tags, é para pesquisar a tag, não é para copiar. E segurando faz você
// selecionar várias"). Only what the file really has is there (owl-stl's models).
AppDialog {
    id: root

    // The file or link to show; read while the window is up.
    property url source
    // The sections the user opened or closed against how they start, by
    // their section: a new language words the page again, and keeps them.
    property list<int> flipped
    // The reader's source while the window is down: nothing to read.
    readonly property url nothing: ""
    // Sections from outside the file, after its own: how the player plays
    // it (MediaInfo's), when the player opens the window.
    property list<infoSection> extra
    // Those sections are the whole window, with no file (AppInfo's); while
    // they are gathered, nothing is missing yet.
    property bool alone: false
    property bool gathering: false
    property string heading: qsTr("Info")
    // The tags picked, by a hold and the taps after it.
    property list<string> picked

    // The home screen's search, for this text.
    signal searchFor(text: string)
    // A line held that opens the OpenGL ES demo (infoRow.demo).
    signal demoHeld()

    function pick(tag: string): void {
        const at = root.picked.indexOf(tag)
        if (at >= 0)
            root.picked.splice(at, 1)
        else
            root.picked.push(tag)
    }

    function search(tags: list<string>): void {
        const text = reader.searchText(tags)
        root.close()
        root.searchFor(text)
    }

    function flip(section: int) {
        const at = root.flipped.indexOf(section)
        if (at >= 0)
            root.flipped.splice(at, 1)
        else
            root.flipped.push(section)
    }

    // A row held: the demo's opens it, any other is copied, as by a tap (a
    // hold that is heard clicks no more).
    function hold(row: infoRow): void {
        if (!row.demo) {
            root.copy(row.value, row.label)
            return
        }
        Haptics.longPress()
        root.demoHeld()
    }

    // A tap on a row, or the foot's copy: the text to the clipboard, and what
    // it was in a toast.
    function copy(text: string, what: string) {
        Clipboard.setText(text)
        toast.show(qsTr("Copied: %1").arg(what))
    }

    objectName: "infoWindow"
    // The rows reach the card's sides, so their tap shows edge to edge.
    padding: 0
    contentHeight: body.implicitHeight
    // As tall as it needs, at most the window less a margin: the sections
    // scroll.
    height: Math.min(root.implicitHeight,
                     (root.Overlay.overlay ? root.Overlay.overlay.height : root.implicitHeight) - 64)

    onSourceChanged: {
        root.flipped.splice(0, root.flipped.length)
        root.picked.splice(0, root.picked.length)
    }
    onClosed: root.picked.splice(0, root.picked.length)

    InfoReader {
        id: reader

        // Up from open() to the end of the closing: the page is there
        // while the window shows, and gone when it is down.
        source: root.visible ? root.source : root.nothing
        extra: root.extra
        alone: root.alone
    }

    ColumnLayout {
        id: body

        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            Layout.leftMargin: 20
            Layout.rightMargin: 4
            spacing: 0

            Label {
                Layout.fillWidth: true
                objectName: "infoHeading"
                text: root.heading
                color: HeadingText.color
                font: HeadingText.font
            }

            CircleButton {
                objectName: "infoCopyAll"
                source: "../icons/copy.svg"
                iconSize: 20
                enabled: reader.page.sections.length > 0
                opacity: enabled ? 1 : 0.45
                Accessible.name: qsTr("Copy all")
                onClicked: {
                    Clipboard.setText(reader.text())
                    toast.show(qsTr("Copied"))
                }
            }

            CircleButton {
                objectName: "infoClose"
                source: "../icons/x.svg"
                iconSize: 20
                Accessible.name: qsTr("Close")
                onClicked: root.close()
            }
        }

        // Everything under the bar scrolls up and down: the header, the
        // reading and the sections (in landscape the window is short; the
        // values wrap, so nothing goes sideways).
        Flickable {
            id: flick

            objectName: "infoScroll"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: content.implicitHeight
            contentHeight: content.implicitHeight
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.DragAndOvershootBounds
            flickDeceleration: Config.flickDeceleration
            maximumFlickVelocity: Config.flickVelocity
            clip: true
            ScrollIndicator.vertical: ScrollIndicator {}

            ColumnLayout {
                id: content

                width: flick.width
                spacing: 0

                // The header: the title, the main facts and the format chips.
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 20
                    Layout.rightMargin: 20
                    Layout.bottomMargin: 12
                    visible: reader.page.title !== ""
                    spacing: 4

                    Label {
                        objectName: "infoTitle"
                        Layout.fillWidth: true
                        text: FileNames.shown(reader.page.title)
                        color: StrongNameText.color
                        font: StrongNameText.font
                        elide: FileNames.elide
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: reader.page.subtitle !== ""
                        text: reader.page.subtitle
                        color: SecondaryText.color
                        font: SecondaryText.font
                        elide: Text.ElideRight
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: reader.page.facts !== ""
                        text: reader.page.facts
                        color: DetailText.color
                        font: DetailText.font
                        wrapMode: Text.Wrap
                    }

                    Flow {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        visible: reader.page.chips.length > 0
                        spacing: 6

                        Repeater {
                            model: reader.page.chips

                            // As the file browser's chips: 4 dp round, ChipText.
                            Rectangle {
                                id: chip

                                required property string modelData

                                implicitWidth: chipLabel.implicitWidth + 12
                                implicitHeight: chipLabel.implicitHeight + 6
                                radius: 4
                                color: Config.fieldColor

                                Label {
                                    id: chipLabel

                                    anchors.centerIn: parent
                                    text: chip.modelData
                                    color: ChipText.color
                                    font: ChipText.font
                                }
                            }
                        }
                    }
                }

                // Reading: FFmpeg's probe of a link waits up to its timeout.
                RowLayout {
                    objectName: "infoBusy"
                    Layout.fillWidth: true
                    Layout.leftMargin: 20
                    Layout.rightMargin: 20
                    Layout.bottomMargin: 10
                    visible: reader.busy
                    spacing: 10

                    BusyIndicator {
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        running: reader.busy
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Reading the file…")
                        color: CaptionText.color
                        font: CaptionText.font
                        wrapMode: Text.Wrap
                    }
                }

                // Read, and nothing in it: a file that isn't there, a document the
                // app can't open yet.
                Label {
                    objectName: "infoEmpty"
                    Layout.fillWidth: true
                    Layout.margins: 20
                    visible: !reader.busy && !root.gathering && reader.page.sections.length === 0
                    text: reader.missing ? qsTr("Not found") : qsTr("Nothing to show")
                    color: HintText.color
                    font: HintText.font
                    wrapMode: Text.Wrap
                }

                Column {
                    id: sections

                    Layout.fillWidth: true
                    visible: reader.page.sections.length > 0
                    bottomPadding: 12

                    Repeater {
                        model: reader.page.sections

                        Column {
                            id: block

                            required property infoPageSection modelData
                            readonly property bool open: block.modelData.open
                                                         !== root.flipped.includes(block.modelData.section)

                            width: sections.width

                            Rectangle {
                                width: block.width
                                height: 1
                                color: Config.currentLineColor
                            }

                            // As a settings choice's header: the title, the
                            // peek while closed, and the chevron.
                            AbstractButton {
                                id: head

                                objectName: "infoSection-" + block.modelData.section
                                width: block.width
                                implicitHeight: 44
                                leftPadding: 20
                                rightPadding: 12
                                Accessible.name: block.modelData.title
                                onClicked: root.flip(block.modelData.section)

                                background: Rectangle {
                                    color: head.down ? Config.currentLineColor : "transparent"
                                }

                                contentItem: RowLayout {
                                    spacing: 8

                                    SectionLabel {
                                        text: block.modelData.title
                                    }

                                    Label {
                                        objectName: "infoPeek-" + block.modelData.section
                                        Layout.fillWidth: true
                                        text: block.open ? "" : block.modelData.peek
                                        color: DetailText.color
                                        font: DetailText.font
                                        elide: Text.ElideRight
                                        horizontalAlignment: Text.AlignRight
                                    }

                                    Icon {
                                        size: 20
                                        source: "../icons/chevron-down.svg"
                                        tint: Config.dimTextColor
                                        rotation: block.open ? chevronTurn.anim.turn : 0

                                        Behavior on rotation {
                                            NumberAnimation {
                                                id: chevronTurn

                                                readonly property IconAnim anim: IconAnim {}

                                                duration: chevronTurn.anim.duration
                                            }
                                        }
                                    }
                                }
                            }

                            Column {
                                width: block.width
                                visible: block.open

                                Repeater {
                                    // Made when the section opens.
                                    model: block.open ? block.modelData.rows : []

                                    // A tap copies the value.
                                    AbstractButton {
                                        id: line

                                        required property infoRow modelData
                                        required property int index

                                        objectName: "infoRow-" + block.modelData.section + "-" + line.index
                                        width: block.width
                                        implicitHeight: Math.max(44, implicitContentHeight + topPadding
                                                                 + bottomPadding)
                                        leftPadding: 20
                                        rightPadding: 20
                                        topPadding: 11
                                        bottomPadding: 11
                                        Accessible.name: line.modelData.label
                                        onClicked: root.copy(line.modelData.value, line.modelData.label)
                                        onPressAndHold: root.hold(line.modelData)

                                        background: Rectangle {
                                            color: line.down ? Config.currentLineColor : "transparent"
                                        }

                                        contentItem: RowLayout {
                                            spacing: 12

                                            Label {
                                                Layout.preferredWidth: line.availableWidth * 0.36
                                                Layout.alignment: Qt.AlignBaseline
                                                text: line.modelData.label
                                                renderType: Text.NativeRendering
                                                color: DetailText.color
                                                font: DetailText.font
                                                wrapMode: Text.Wrap
                                            }

                                            Label {
                                                objectName: "infoValue-" + block.modelData.section
                                                            + "-" + line.index
                                                Layout.fillWidth: true
                                                Layout.alignment: Qt.AlignBaseline
                                                text: FileNames.inInfo(line.modelData.value,
                                                                       reader.page.title, root.source)
                                                renderType: Text.NativeRendering
                                                color: BodyText.color
                                                font: BodyText.font
                                                // Between words; a path or a codec
                                                // too long for a line, anywhere.
                                                wrapMode: Text.Wrap
                                            }
                                        }
                                    }
                                }
                            }

                            // The tags, each a chip.
                            Flow {
                                x: 20
                                width: block.width - 40
                                visible: block.open && block.modelData.chips.length > 0
                                topPadding: 2
                                bottomPadding: 14
                                spacing: 6

                                Repeater {
                                    model: block.open ? block.modelData.chips : []

                                    AbstractButton {
                                        id: tag

                                        required property string modelData
                                        required property int index
                                        readonly property bool chosen: root.picked.includes(tag.modelData)

                                        objectName: "infoTag-" + block.modelData.section + "-" + tag.index
                                        implicitWidth: implicitContentWidth + leftPadding + rightPadding
                                        implicitHeight: 32
                                        leftPadding: 12
                                        rightPadding: 12
                                        Accessible.name: tag.modelData
                                        Accessible.checked: tag.chosen
                                        onClicked: {
                                            if (root.picked.length > 0)
                                                root.pick(tag.modelData)
                                            else
                                                root.search([tag.modelData])
                                        }
                                        onPressAndHold: {
                                            Haptics.longPress()
                                            root.pick(tag.modelData)
                                        }

                                        background: Rectangle {
                                            radius: 16
                                            color: tag.down ? Config.pressedColor
                                                 : tag.chosen ? Config.activeColor : Config.currentLineColor
                                            border.width: tag.chosen ? 2 : 0
                                            border.color: Config.highlightColor
                                        }

                                        contentItem: Label {
                                            text: tag.modelData
                                            renderType: Text.NativeRendering
                                            color: ChipText.color
                                            font: ChipText.font
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // The tags picked: how many, none again, copied, searched for.
        RowLayout {
            objectName: "infoTagFoot"
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            Layout.leftMargin: 20
            Layout.rightMargin: 16
            visible: root.picked.length > 0
            spacing: 4

            Label {
                objectName: "infoTagCount"
                Layout.fillWidth: true
                text: qsTr("%n tag(s)", "", root.picked.length)
                color: CaptionText.color
                font: CaptionText.font
                elide: Text.ElideRight
            }

            CircleButton {
                objectName: "infoTagClear"
                source: "../icons/x.svg"
                iconSize: 20
                Accessible.name: qsTr("Clear")
                onClicked: root.picked.splice(0, root.picked.length)
            }

            CircleButton {
                objectName: "infoTagCopy"
                source: "../icons/copy.svg"
                iconSize: 20
                Accessible.name: qsTr("Copy")
                onClicked: root.copy(reader.searchText(root.picked), reader.searchText(root.picked))
            }

            DialogButton {
                objectName: "infoTagSearch"
                kind: "primary"
                text: qsTr("Search")
                onClicked: root.search(root.picked)
            }
        }
    }

    Toast {
        id: toast

        objectName: "infoToast"
    }
}
