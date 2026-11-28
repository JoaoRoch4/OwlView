// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import io.qt.filenameprovider
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config

// A settings row with a choice (README §5): its label, an optional line, the
// current option and a chevron; a tap opens the options under it as radio
// rows (40 dp, an 18 dp ring, an 8 dp dot), and picking one closes them. The
// panel keeps one open at a time (open, toggled).
ColumnLayout {
    id: root

    property string label
    property string subtitle
    property list<string> options
    property int current: 0
    property bool open: false

    signal toggled()
    signal picked(int index)

    spacing: 0

    AbstractButton {
        id: header

        objectName: root.objectName + "-header"
        Layout.fillWidth: true
        // As tall as the taller of the texts and the value, which wraps.
        implicitHeight: Math.max(48, texts.implicitHeight + 8, valueText.implicitHeight + 8)
        leftPadding: 4
        rightPadding: 4
        Accessible.name: root.label
        onClicked: root.toggled()

        background: Rectangle {
            radius: 6
            color: header.down ? Config.currentLineColor : "transparent"
        }

        contentItem: RowLayout {
            spacing: 12

            ColumnLayout {
                id: texts

                objectName: root.objectName + "-texts"
                Layout.fillWidth: true
                spacing: 2

                Label {
                    Layout.fillWidth: true
                    text: root.label
                    color: Config.secondaryColor
                    font.pixelSize: 15
                    wrapMode: Text.Wrap
                }

                Label {
                    Layout.fillWidth: true
                    visible: root.subtitle !== ""
                    text: root.subtitle
                    color: Config.secondaryTextColor
                    font.pixelSize: 12
                    lineHeight: 1.35
                    wrapMode: Text.Wrap
                }
            }

            // The current option, at most a third of the row: a long one
            // ("Fill when its shape is close (crops up to 12 %)") wraps
            // instead of squeezing the label and its line to nothing and
            // drawing over them (the user's print, 2026-11-28). Two fifths
            // left the texts 169 of a 360 dp row; a third leaves them 192,
            // more than half (tst_ui_fullscreenfill).
            Label {
                id: valueText

                objectName: root.objectName + "-value"
                Layout.maximumWidth: header.availableWidth / 3
                text: root.options[root.current] ?? ""
                color: Config.dimTextColor
                font.pixelSize: 14
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignRight
            }

            Icon {
                size: 18
                source: "icons/chevron-down.svg"
                tint: Config.dimTextColor
                rotation: root.open ? chevronTurn.anim.turn : 0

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

    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: 2
        Layout.bottomMargin: 6
        Layout.leftMargin: 4
        visible: root.open
        spacing: 0

        Repeater {
            model: root.options

            delegate: AbstractButton {
                id: option

                required property int index
                // "<the choice's objectName>-<index>", for the screen tests.
                objectName: root.objectName + "-" + option.index
                required property string modelData
                readonly property bool chosen: index === root.current

                Layout.fillWidth: true
                implicitHeight: 40
                leftPadding: 4
                rightPadding: 4
                Accessible.role: Accessible.RadioButton
                Accessible.name: option.modelData
                Accessible.checked: option.chosen
                onClicked: root.picked(option.index)

                background: Rectangle {
                    radius: 6
                    color: option.down ? Config.currentLineColor : "transparent"
                }

                contentItem: RowLayout {
                    spacing: 12

                    Rectangle {
                        Layout.preferredWidth: 18
                        Layout.preferredHeight: 18
                        radius: 9
                        color: "transparent"
                        border.width: 2
                        border.color: option.chosen ? Config.highlightColor
                                                    : Config.secondaryTextColor

                        Rectangle {
                            anchors.centerIn: parent
                            width: 8
                            height: 8
                            radius: 4
                            color: Config.highlightColor
                            visible: option.chosen
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: option.modelData
                        color: option.chosen ? Config.secondaryColor : Config.dimTextColor
                        font.pixelSize: 14
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
