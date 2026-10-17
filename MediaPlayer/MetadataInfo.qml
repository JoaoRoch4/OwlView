// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The info tab: MediaInfo's sections (C++), a title each and then its
// label/value rows, already worded. A tap on a row copies its value; "Copy
// all" copies everything (Clipboard, C++).
Item {
    id: root

    property list<var> sections

    Flickable {
        id: flick

        anchors.fill: parent
        anchors.margins: 15
        contentHeight: column.implicitHeight
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        flickDeceleration: Config.flickDeceleration
        maximumFlickVelocity: Config.flickVelocity
        clip: true

        Column {
            id: column

            width: flick.width
            spacing: 18

            RowLayout {
                width: column.width
                visible: root.sections.length > 0
                spacing: 8

                Label {
                    id: copied

                    function show() {
                        copied.opacity = 1
                        copiedTimer.restart()
                    }

                    Layout.fillWidth: true
                    opacity: 0
                    text: qsTr("Copied")
                    color: "#aaaaaa"
                    font.pixelSize: 14

                    Timer {
                        id: copiedTimer

                        interval: 1500
                        onTriggered: copied.opacity = 0
                    }
                }

                Button {
                    text: qsTr("Copy all")
                    flat: true
                    Material.foreground: "white"
                    onClicked: {
                        Clipboard.setSections(root.sections)
                        copied.show()
                    }
                }
            }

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

                            TapHandler {
                                onTapped: {
                                    Clipboard.setText(line.modelData.value)
                                    copied.show()
                                }
                            }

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
