// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The Image Board Helper server's log (the user, 2026-12-16: "Crie uma
// janela de log do script"; docs/superpowers/specs/2026-12-14-janela-de-
// log-design.md §7 and §8): the server's lines (owl.bridge) and the
// script's own, which it sends by POST /v1/log (owl.bridge.ibh.script),
// none of the rest of the app's. The same list as the log window
// (LogView), filtered by category in LogModel; the field filters by text,
// and Copy puts the shown lines on the clipboard. Opened from
// ScriptBridgeSettings.
AppDialog {
    id: root

    objectName: "bridgeLogWindow"
    padding: 0
    width: Math.min(520, (root.Overlay.overlay ? root.Overlay.overlay.width : 520) - 16)
    height: Math.min(760, (root.Overlay.overlay ? root.Overlay.overlay.height : 760) - 48)

    background: GlassSurface {
        draw: DrawLogWindow {}
        backdrop: ApplicationWindow.contentItem
    }

    onOpened: logView.toEnd()

    LogModel {
        id: bridgeLines

        // The category and those under it: the script's own lines too.
        categoryFilter: "owl.bridge"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // "Userscript log", how many lines show, and ✕.
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            Layout.leftMargin: 20
            Layout.rightMargin: 4
            spacing: 8

            Label {
                text: qsTr("Userscript log")
                color: HeadingText.color
                font: HeadingText.font
            }

            Label {
                objectName: "bridgeLogShown"
                Layout.fillWidth: true
                text: qsTr("%n line(s)", "", bridgeLines.count)
                color: CaptionText.color
                font: CaptionText.font
            }

            CircleButton {
                objectName: "bridgeLogClose"
                source: "../icons/x.svg"
                Accessible.name: qsTr("Close")
                onClicked: root.close()
            }
        }

        SearchBox {
            id: filterField

            objectName: "bridgeLogFilter"
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            hint: qsTr("Filter lines")
            onTextChanged: bridgeLines.textFilter = filterField.text
        }

        LogView {
            id: logView

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 8
            lines: bridgeLines
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Config.currentLineColor
        }

        DialogButton {
            objectName: "bridgeLogCopy"
            Layout.alignment: Qt.AlignRight
            Layout.margins: 16
            kind: "text"
            text: qsTr("Copy")
            onClicked: bridgeLines.copyToClipboard()
        }
    }
}
