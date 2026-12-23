// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.qt.filenameprovider

// A titled list of credits: each line a link to its page, and beside it the
// arrow that opens its licence, read only then.
ColumnLayout {
    id: root

    // Its lines' names in the tests: "credit-<name>-<index>".
    required property string name
    required property string title
    required property list<credit> credits

    spacing: 0

    SectionLabel {
        Layout.leftMargin: 4
        Layout.topMargin: 12
        text: root.title
    }

    Repeater {
        model: root.credits

        delegate: ColumnLayout {
            id: entry

            required property credit modelData
            required property int index
            readonly property string place: root.name + "-" + entry.index
            property bool open: false

            Layout.fillWidth: true
            Layout.leftMargin: 4
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.minimumHeight: 44
                spacing: 4

                DrawnText {
                    objectName: "credit-" + entry.place
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    Layout.bottomMargin: 6
                    look: LinkText
                    textFormat: Text.StyledText
                    text: entry.modelData.url === "" ? entry.modelData.text
                          : LinkText.inLink(entry.modelData.url, entry.modelData.text)
                    wrapMode: Text.Wrap
                }

                CircleButton {
                    objectName: "creditOpen-" + entry.place
                    visible: entry.modelData.licence !== ""
                    source: "../icons/chevron-down.svg"
                    iconSize: 20
                    rotation: entry.open ? 180 : 0
                    Accessible.name: qsTr("Licence")
                    onClicked: entry.open = !entry.open
                }
            }

            DrawnText {
                objectName: "creditNotice-" + entry.place
                Layout.fillWidth: true
                Layout.rightMargin: 4
                Layout.bottomMargin: 12
                visible: entry.open
                look: DetailText
                textFormat: Text.PlainText
                text: entry.open ? Credits.notice(entry.modelData.licence) : ""
                wrapMode: Text.Wrap
            }
        }
    }
}
