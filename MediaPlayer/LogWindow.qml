// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The log window (docs/superpowers/specs/2026-12-14-janela-de-log-design.md
// §5): the app's log as it runs. The chips pick the least a shown line
// matters (only here: what the log keeps is the level in Settings), the
// field filters by text, and the box runs the app's commands (AppCommands:
// Enter runs, the arrows walk this run's commands, the chips above it
// complete a name). Copy puts the shown lines on the clipboard. LogModel
// (C++) holds the lines; this shows them and passes the taps on.
AppDialog {
    id: root

    required property AppCommands commands

    // The level chips' names, by LogModel.Level.
    readonly property list<string> levelNames: [qsTr("Debug"), qsTr("Info"), qsTr("Warning"), qsTr("Error")]

    // Runs the box's line; the command and its answer come into the log.
    function runCommand(): void {
        const line = commandBox.text
        if (line.trim() === "")
            return
        logLines.run(line)
        commandBox.clear()
        logView.toEnd()
    }

    objectName: "logWindow"
    padding: 0
    width: Math.min(520, (root.Overlay.overlay ? root.Overlay.overlay.width : 520) - 16)
    height: Math.min(760, (root.Overlay.overlay ? root.Overlay.overlay.height : 760) - 48)

    background: GlassSurface {
        draw: DrawLogWindow {}
        backdrop: ApplicationWindow.contentItem
    }

    onOpened: logView.toEnd()

    LogModel {
        id: logLines

        commands: root.commands
    }

    Connections {
        target: root.commands

        function onClearRequested(): void {
            logLines.clear()
        }

        function onFilterRequested(text: string): void {
            filterField.text = text
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // "Log", how many lines show, and ✕.
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            Layout.leftMargin: 20
            Layout.rightMargin: 4
            spacing: 8

            Label {
                text: qsTr("Log")
                color: HeadingText.color
                font: HeadingText.font
            }

            Label {
                objectName: "logShown"
                Layout.fillWidth: true
                text: qsTr("%n line(s)", "", logLines.count)
                color: CaptionText.color
                font: CaptionText.font
            }

            CircleButton {
                objectName: "logWindowClose"
                source: "icons/x.svg"
                Accessible.name: qsTr("Close")
                onClicked: root.close()
            }
        }

        // The least a shown line matters.
        Row {
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            spacing: 6

            Repeater {
                model: 4

                delegate: AbstractButton {
                    id: chip

                    required property int index

                    objectName: "logLevel-" + ["Debug", "Info", "Warning", "Error"][chip.index]
                    height: 32
                    leftPadding: 10
                    rightPadding: 10
                    focusPolicy: Qt.NoFocus
                    text: root.levelNames[chip.index]
                    onClicked: logLines.minimumLevel = chip.index
                    contentItem: Label {
                        text: chip.text
                        color: ChipText.color
                        font: ChipText.font
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 4
                        color: chip.down ? Config.pressedColor
                             : logLines.minimumLevel === chip.index ? Config.activeColor : Config.fieldColor
                    }
                }
            }
        }

        SearchBox {
            id: filterField

            objectName: "logFilter"
            Layout.fillWidth: true
            Layout.topMargin: 12
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            hint: qsTr("Filter lines")
            onTextChanged: logLines.textFilter = filterField.text
        }

        LogView {
            id: logView

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 8
            lines: logLines
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Config.currentLineColor
        }

        // The commands whose name starts as the box's text does.
        Flow {
            objectName: "logSuggestions"
            Layout.fillWidth: true
            Layout.topMargin: 8
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            visible: suggestions.count > 0
            spacing: 6

            Repeater {
                id: suggestions

                model: commandBox.text !== "" && commandBox.text.indexOf(" ") < 0
                       ? root.commands.complete(commandBox.text) : []

                delegate: AbstractButton {
                    id: suggestion

                    required property string modelData

                    objectName: "logSuggestion-" + suggestion.modelData
                    height: 28
                    leftPadding: 8
                    rightPadding: 8
                    focusPolicy: Qt.NoFocus
                    text: suggestion.modelData
                    onClicked: {
                        commandBox.text = suggestion.modelData + " "
                        commandBox.forceActiveFocus()
                    }
                    contentItem: Label {
                        text: suggestion.text
                        color: ChipText.color
                        font.family: "monospace"
                        font.pixelSize: ChipText.font.pixelSize
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 4
                        color: suggestion.down ? Config.pressedColor : Config.fieldColor
                    }
                }
            }
        }

        // The command box, and Copy.
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            spacing: 8

            SearchBox {
                id: commandBox

                objectName: "logCommand"
                Layout.fillWidth: true
                glyph: false
                hint: qsTr("Command (help lists them)")
                font.family: "monospace"
                Keys.onReturnPressed: root.runCommand()
                Keys.onEnterPressed: root.runCommand()
                Keys.onUpPressed: commandBox.text = logLines.previousCommand()
                Keys.onDownPressed: commandBox.text = logLines.nextCommand()
            }

            DialogButton {
                objectName: "logCopy"
                kind: "text"
                text: qsTr("Copy")
                onClicked: logLines.copyToClipboard()
            }
        }
    }
}
