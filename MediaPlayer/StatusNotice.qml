// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// What is under way before playing (yt-dlp resolving a link: the first time
// it also unpacks itself), so the wait isn't a blank screen: a spinner and
// the text, centred in its parent. The label sizes itself (its text's
// width, at most the parent's less the margins): the column's width once
// came from its children while the label took the column's, which shrank
// both to the spinner's 60 dp and broke the words ("Resolvi / ng the /
// link…", the user's print in a floating window, 2026-11-16).
Column {
    id: root

    property string text

    anchors.centerIn: parent
    spacing: 16
    visible: root.text !== ""

    BusyIndicator {
        anchors.horizontalCenter: parent.horizontalCenter
        running: root.visible
    }

    Label {
        objectName: "statusLabel"
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(implicitWidth, (root.parent ? root.parent.width : implicitWidth) - 48)
        text: root.text
        color: TitleText.color
        font: TitleText.font
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
    }
}
