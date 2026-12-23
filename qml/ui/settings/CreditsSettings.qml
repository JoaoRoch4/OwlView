// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import io.qt.filenameprovider

// Settings → Credits: where the icons come from (Credits, C++), each line a
// link to its page, with the licence's notice under it when it asks for one.
ColumnLayout {
    spacing: 12

    SectionLabel {
        Layout.leftMargin: 4
        text: qsTr("Icons")
    }

    Repeater {
        model: Credits.icons

        delegate: ColumnLayout {
            id: entry

            required property credit modelData
            required property int index

            Layout.fillWidth: true
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            spacing: 8

            DrawnText {
                objectName: "credit-" + entry.index
                Layout.fillWidth: true
                look: LinkText
                textFormat: Text.StyledText
                text: LinkText.inLink(entry.modelData.url, entry.modelData.text)
                wrapMode: Text.Wrap
            }

            DrawnText {
                objectName: "creditNotice-" + entry.index
                Layout.fillWidth: true
                visible: entry.modelData.notice !== ""
                look: DetailText
                text: entry.modelData.notice
                wrapMode: Text.Wrap
            }
        }
    }
}
