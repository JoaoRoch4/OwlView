// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The tags window (docs/superpowers/specs/2026-12-09-janela-de-tags-design.md,
// the canvas "OwlView · Janela de Tags"): every tag of the library with how
// many media have it, the name filter, the namespaces' chips and the order;
// a tap on a row includes the tag, again excludes it, again lets it go, and
// Search hands the query to the home screen's search. TagBrowser (C++)
// holds the list; this shows it and passes the taps on.
AppDialog {
    id: root

    // Search: the query for the home screen's bar.
    signal searchFor(text: string)

    // A new opening from the bar's text ("" from the rail): its tags
    // marked, the filter empty.
    function openWith(barText: string): void {
        browser.begin(barText)
        filterField.clear()
        root.open()
    }

    // A chip's name, by TagSpace.id.
    function spaceName(id: string): string {
        switch (id) {
        case "all": return qsTr("All")
        case "general": return qsTr("General")
        case "character": return qsTr("Character")
        case "series": return qsTr("Series")
        case "creator": return qsTr("Creator")
        case "meta": return qsTr("Meta")
        case "rating": return qsTr("Rating")
        }
        return id
    }

    objectName: "tagWindow"
    padding: 0
    width: Math.min(324, (root.Overlay.overlay ? root.Overlay.overlay.width : 324) - 36)
    height: Math.min(680, (root.Overlay.overlay ? root.Overlay.overlay.height : 680) - 64)

    draw: DrawTagWindow {}

    onAboutToShow: browser.load()
    onClosed: browser.closed()

    TagBrowser {
        id: browser
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // "Tags", how many, and ✕.
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            Layout.leftMargin: 20
            Layout.rightMargin: 4
            spacing: 8

            Label {
                text: qsTr("Tags")
                color: HeadingText.color
                font: HeadingText.font
            }

            Label {
                objectName: "tagTotal"
                Layout.fillWidth: true
                text: browser.total
                color: CaptionText.color
                font: CaptionText.font
            }

            CircleButton {
                objectName: "tagWindowClose"
                source: "../icons/x.svg"
                Accessible.name: qsTr("Close")
                onClicked: root.close()
            }
        }

        SearchBox {
            id: filterField

            objectName: "tagFilter"
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            hint: qsTr("Filter tags")
            onTextChanged: browser.filter = filterField.text
        }

        // The namespaces, with the library's tags in each.
        ListView {
            id: chips

            objectName: "tagSpaces"
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            Layout.topMargin: 12
            orientation: ListView.Horizontal
            spacing: 6
            leftMargin: 16
            rightMargin: 16
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: browser.spaces
            delegate: AbstractButton {
                id: chip

                required property tagSpace modelData

                objectName: "tagSpace-" + chip.modelData.id
                height: 32
                leftPadding: 10
                rightPadding: 10
                focusPolicy: Qt.NoFocus
                text: root.spaceName(chip.modelData.id) + "  " + chip.modelData.count
                onClicked: browser.space = chip.modelData.id
                contentItem: Label {
                    text: chip.text
                    color: ChipText.color
                    font: ChipText.font
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 4
                    color: chip.down ? Config.pressedColor
                         : chip.modelData.on ? Config.activeColor : Config.fieldColor
                }
            }
        }

        // How many show, and the order.
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            Layout.leftMargin: 20
            Layout.rightMargin: 12

            Label {
                objectName: "tagShown"
                Layout.fillWidth: true
                text: qsTr("%n tag(s)", "", browser.shown)
                color: CaptionText.color
                font: CaptionText.font
            }

            AbstractButton {
                id: order

                objectName: "tagOrder"
                focusPolicy: Qt.NoFocus
                leftPadding: 8
                rightPadding: 8
                implicitHeight: 32
                text: browser.byName ? qsTr("A–Z") : qsTr("Most used")
                onClicked: browser.byName = !browser.byName
                contentItem: Label {
                    text: order.text
                    color: ChipText.color
                    font: ChipText.font
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 4
                    color: order.down ? Config.pressedColor : "transparent"
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: list

                objectName: "tagList"
                anchors.fill: parent
                clip: true
                model: browser
                boundsBehavior: Flickable.StopAtBounds
                flickDeceleration: Config.flickDeceleration
                maximumFlickVelocity: Config.flickVelocity
                ScrollIndicator.vertical: ScrollIndicator {}
                // Only a tap that doesn't scroll marks: a drag takes the
                // press from the row.
                delegate: ItemDelegate {
                    id: row

                    required property int index
                    required property string name
                    required property string label
                    required property string ns
                    required property int uses
                    required property int mark

                    objectName: "tagRow-" + (row.ns !== "" ? row.ns + ":" : "") + row.name
                    width: list.width
                    height: 48
                    focusPolicy: Qt.NoFocus
                    leftPadding: 16
                    rightPadding: 16
                    onClicked: browser.cycle(row.index)
                    background: Rectangle {
                        color: row.down ? Config.pressedColor
                             : row.mark === 1 ? Config.activeColor : "transparent"
                    }
                    contentItem: RowLayout {
                        spacing: 8

                        // + included, − excluded.
                        Label {
                            objectName: "tagRowMark"
                            Layout.preferredWidth: 12
                            text: row.mark === 1 ? "+" : row.mark === 2 ? "−" : ""
                            renderType: Text.NativeRendering
                            color: row.mark === 2 ? Config.errorColor : Config.highlightColor
                            font: BodyText.font
                        }

                        Label {
                            Layout.fillWidth: true
                            text: row.label
                            renderType: Text.NativeRendering
                            color: BodyText.color
                            font.family: BodyText.font.family
                            font.pixelSize: BodyText.font.pixelSize
                            font.weight: BodyText.font.weight
                            font.strikeout: row.mark === 2
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            visible: row.ns !== ""
                            implicitWidth: nsLabel.implicitWidth + 12
                            implicitHeight: 20
                            radius: 3
                            color: Colors.tagColor(row.ns)

                            Label {
                                id: nsLabel

                                anchors.centerIn: parent
                                text: row.ns
                                renderType: Text.NativeRendering
                                color: TagText.color
                                font: TagText.font
                            }
                        }

                        Label {
                            text: row.uses
                            renderType: Text.NativeRendering
                            color: CaptionText.color
                            font: CaptionText.font
                        }
                    }
                }
            }

            ColumnLayout {
                objectName: "tagEmpty"
                anchors.centerIn: parent
                width: parent.width - 48
                visible: !browser.loading && browser.shown === 0
                spacing: 4

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: browser.total === 0 ? qsTr("No tags yet") : qsTr("No tag with that name")
                    color: BodyText.color
                    font: BodyText.font
                    wrapMode: Text.Wrap
                }

                Label {
                    Layout.fillWidth: true
                    visible: browser.total === 0
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Tags come with the Image Board Helper's downloads and from inside the files.")
                    color: CaptionText.color
                    font: CaptionText.font
                    wrapMode: Text.Wrap
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Config.currentLineColor
        }

        // The tags picked, and Search.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            spacing: 10

            Label {
                objectName: "tagPickHint"
                Layout.fillWidth: true
                visible: browser.picked.length === 0
                text: qsTr("Tap a tag to search for it; again to exclude it")
                color: CaptionText.color
                font: CaptionText.font
                wrapMode: Text.Wrap
            }

            Flow {
                objectName: "tagPicked"
                Layout.fillWidth: true
                visible: browser.picked.length > 0
                spacing: 6

                Repeater {
                    model: browser.picked

                    delegate: Rectangle {
                        id: pickedChip

                        required property pickedTag modelData

                        implicitWidth: pickedLabel.implicitWidth + 16
                        implicitHeight: 26
                        radius: 4
                        color: Config.fieldColor

                        Label {
                            id: pickedLabel

                            anchors.centerIn: parent
                            text: (pickedChip.modelData.excluded ? "−" : "+")
                                  + pickedChip.modelData.name.replace(/_/g, " ")
                            color: pickedChip.modelData.excluded ? Config.errorColor : ChipText.color
                            font: ChipText.font
                        }
                    }
                }
            }

            DialogButton {
                objectName: "tagSearch"
                Layout.alignment: Qt.AlignRight
                kind: "primary"
                text: qsTr("Search")
                enabled: browser.picked.length > 0
                opacity: enabled ? 1 : 0.38
                onClicked: {
                    root.searchFor(browser.searchText())
                    root.close()
                }
            }
        }
    }
}
