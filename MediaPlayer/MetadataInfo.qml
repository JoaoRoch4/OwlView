// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material
import Config

// The info tab: MediaInfo's sections (C++), a title each and then its
// label/value rows, already worded.
Item {
    id: root

    property list<var> sections

    Flickable {
        id: flick

        anchors.fill: parent
        anchors.margins: 15
        contentHeight: column.implicitHeight
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Column {
            id: column

            width: flick.width
            spacing: 18

            Repeater {
                model: root.sections

                Column {
                    id: block

                    required property var modelData

                    width: column.width
                    spacing: 6

                    Label {
                        text: block.modelData.title
                        color: Config.highlightColor
                        font.pixelSize: 15
                        font.bold: true
                    }

                    Repeater {
                        model: block.modelData.rows

                        RowLayout {
                            id: line

                            required property var modelData

                            width: block.width
                            spacing: 12

                            Label {
                                Layout.preferredWidth: block.width * 0.36
                                Layout.alignment: Qt.AlignTop
                                text: line.modelData.label
                                color: "#aaaaaa"
                                font.pixelSize: 15
                                elide: Text.ElideRight
                            }

                            Label {
                                Layout.fillWidth: true
                                text: line.modelData.value
                                color: "white"
                                font.pixelSize: 15
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }
        }
    }

    Label {
        visible: !root.sections.length
        anchors.centerIn: parent
        text: qsTr("Nothing playing")
        color: "#aaaaaa"
        font.pixelSize: 16
    }
}
