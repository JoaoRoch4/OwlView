// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The log's lines (LogModel; docs/superpowers/specs/2026-12-14-janela-de-
// log-design.md §5), in a monospaced font, each wrapped, with its level as
// a coloured tag. It follows new lines while it is at its end and stops
// when the finger takes it up; ↓ goes back to the end. The log window has
// one, and each server's window will have its own (filtered by category).
Item {
    id: root

    required property LogModel lines

    // To the newest line, following again.
    function toEnd(): void {
        list.positionViewAtEnd()
        root.lines.following = true
    }

    // A level's colour (LogModel.Level): Debug grey, Info the text's,
    // Warning amber, Error red.
    function levelColor(level: int): color {
        switch (level) {
        case LogModel.Debug: return Config.highlightColor
        case LogModel.Warning: return Config.warningColor
        case LogModel.Error: return Config.errorColor
        }
        return BodyText.color
    }

    // A level's tag, as the chips name it.
    function levelTag(level: int): string {
        switch (level) {
        case LogModel.Debug: return "D"
        case LogModel.Warning: return "W"
        case LogModel.Error: return "E"
        }
        return "I"
    }

    ListView {
        id: list

        objectName: "logList"
        anchors.fill: parent
        clip: true
        model: root.lines
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: Config.flickDeceleration
        maximumFlickVelocity: Config.flickVelocity
        ScrollIndicator.vertical: ScrollIndicator {}
        // The rows are reused as they scroll, not made again (a flood made
        // and dropped them every frame, perf 2026-12-14).
        reuseItems: true
        // The finger takes the list: it stops following at once, so the
        // jump to the end never fights the drag; back at the end, it
        // follows again.
        onMovementStarted: root.lines.following = false
        onMovementEnded: root.lines.following = list.atYEnd
        onCountChanged: {
            if (root.lines.following)
                list.positionViewAtEnd()
        }

        delegate: Item {
            id: row

            required property int level
            required property string time
            required property string category
            required property string message

            width: list.width
            height: Math.max(tag.implicitHeight, text.implicitHeight) + 4

            // Drawn from ready glyphs, not as the app's curves (DrawText):
            // twenty lines of curves took 25 ms a frame, these 1.
            Label {
                id: tag

                x: 12
                y: 2
                width: 14
                text: root.levelTag(row.level)
                color: root.levelColor(row.level)
                font.family: "monospace"
                renderType: Text.NativeRendering
                font.pixelSize: CaptionText.font.pixelSize
                font.weight: Font.DemiBold
            }

            Label {
                id: text

                x: tag.x + tag.width + 4
                y: 2
                width: list.width - x - 12
                text: row.time + " " + row.category + ": " + row.message
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                color: row.level === LogModel.Info ? BodyText.color : root.levelColor(row.level)
                font.family: "monospace"
                renderType: Text.NativeRendering
                font.pixelSize: CaptionText.font.pixelSize
            }
        }
    }

    CircleButton {
        objectName: "logToEnd"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 8
        visible: !root.lines.following
        source: "../icons/chevron-down.svg"
        Accessible.name: qsTr("To the newest line")
        onClicked: root.toEnd()
    }
}
