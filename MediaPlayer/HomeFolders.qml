// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The home screen's Folders (README §0): the folders holding media, from
// HomeFeed, the one with the newest file first, each with how many it holds
// and NEW when one is unseen; then "Browse storage". A tap opens a folder in
// place (HomeScreen shows its files).
ListView {
    id: root

    required property list<homeFolder> folders

    signal opened(homeFolder folder)
    signal browse()

    model: root.folders
    topMargin: 4
    bottomMargin: 24
    boundsBehavior: Flickable.DragAndOvershootBounds
    flickDeceleration: Config.flickDeceleration
    maximumFlickVelocity: Config.flickVelocity

    header: Item {
        width: root.width
        height: label.implicitHeight + 16

        SectionLabel {
            id: label

            x: 16
            anchors.verticalCenter: parent.verticalCenter
            text: root.count === 1 ? qsTr("1 folder") : qsTr("%1 folders").arg(root.count)
        }
    }

    delegate: AbstractButton {
        id: row

        required property homeFolder modelData

        width: root.width
        implicitHeight: 64
        leftPadding: 16
        rightPadding: 16
        Accessible.name: row.modelData.name
        onClicked: root.opened(row.modelData)

        background: Rectangle {
            color: row.down ? Config.currentLineColor : "transparent"
        }

        contentItem: RowLayout {
            spacing: 16

            Icon {
                size: 36
                source: "icons/folder_closed.svg"
                tint: Config.highlightColor
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    // As wide as its name, narrower (elided) only when the
                    // row is: the spacer after it takes what is left (with
                    // both filling, they split the row and names were cut
                    // with room to spare).
                    Layout.preferredWidth: implicitWidth
                    Layout.minimumWidth: 0
                    Layout.alignment: Qt.AlignBaseline
                    text: row.modelData.name
                    color: "white"
                    font.pixelSize: 16
                    elide: Text.ElideRight
                }

                Label {
                    Layout.alignment: Qt.AlignBaseline
                    text: String(row.modelData.count)
                    color: Config.secondaryTextColor
                    font.pixelSize: 13
                }

                NewBadge {
                    visible: row.modelData.isNew
                }

                Item {
                    Layout.fillWidth: true
                }
            }
        }
    }

    footer: HomeBrowseRow {
        width: root.width
        onClicked: root.browse()
    }
}
