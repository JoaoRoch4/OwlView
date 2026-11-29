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

    property list<infoSection> sections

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
                    color: SecondaryText.color
                    font: SecondaryText.font

                    Behavior on opacity {
                        NumberAnimation {
                            id: copiedFade

                            readonly property FadeAnim anim: FadeAnim {}

                            duration: copiedFade.anim.duration
                        }
                    }

                    Timer {
                        id: copiedTimer

                        interval: copiedFade.anim.waitDuration
                        onTriggered: copied.opacity = 0
                    }
                }

                AbstractButton {
                    id: copyAll

                    implicitWidth: copyLabel.implicitWidth + 24
                    implicitHeight: 36
                    Accessible.name: qsTr("Copy all")
                    onClicked: {
                        Clipboard.setSections(root.sections)
                        copied.show()
                    }

                    background: Rectangle {
                        radius: 18
                        color: copyAll.down ? Config.pressedColor : "transparent"
                    }

                    contentItem: Label {
                        id: copyLabel

                        text: qsTr("Copy all")
                        color: ActionText.color
                        font: ActionText.font
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            Repeater {
                model: root.sections

                Column {
                    id: block

                    required property infoSection modelData

                    width: column.width
                    spacing: 6

                    Label {
                        text: block.modelData.title
                        color: SubheadText.color
                        font: SubheadText.font
                    }

                    Repeater {
                        model: block.modelData.rows

                        RowLayout {
                            id: line

                            required property infoRow modelData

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
                                color: HintText.color
                                font: HintText.font
                                elide: Text.ElideRight
                            }

                            Label {
                                Layout.fillWidth: true
                                text: line.modelData.value
                                color: BodyText.color
                                font: BodyText.font
                                // Paths and codecs have long words.
                                wrapMode: Text.WrapAnywhere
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
        color: NameText.quietColor
        font: NameText.font
    }
}
