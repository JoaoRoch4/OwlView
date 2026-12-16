// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// The search box of the drawers, opened under the header by its search
// button: what is typed filters the list (in C++); ✕ clears it. A 40 dp
// filled field, a faint line under it, as the design's. The home screen's
// has no magnifier in it (glyph). Not "SearchField": Qt 6.10 brought a
// control of that name, and the import of QtQuick.Controls won over this
// file (the drawers got Qt's, unnoticed, until the home screen's glyph and
// clear() showed it).
TextField {
    id: root

    property bool glyph: true
    // What to search, shown while the box is empty. Not placeholderText:
    // Material floats that above the text instead of hiding it.
    property string hint

    implicitHeight: 40
    topPadding: 0
    bottomPadding: 0
    leftPadding: glyph ? 36 : 12
    rightPadding: clear.visible ? 40 : 12
    verticalAlignment: TextInput.AlignVCenter
    font: BodyText.font
    color: BodyText.color
    placeholderTextColor: Config.secondaryTextColor
    inputMethodHints: Qt.ImhNoPredictiveText

    background: Rectangle {
        color: Config.fieldColor
        topLeftRadius: 4
        topRightRadius: 4

        Rectangle {
            objectName: "searchLine"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: root.activeFocus ? 2 : 1
            color: root.activeFocus ? Config.secondaryColor : Config.secondaryTextColor
        }
    }

    Label {
        anchors.fill: parent
        leftPadding: root.leftPadding
        verticalAlignment: Text.AlignVCenter
        visible: root.text === "" && root.preeditText === ""
        text: root.hint
        color: Config.secondaryTextColor
        font: root.font
        elide: Text.ElideRight
    }

    // The app's search icon: a "⌕" (U+2315) came out as an empty box on
    // the phone, which no font of Android's has (the user's print of
    // 2026-11-18).
    Icon {
        objectName: "searchGlyph"
        visible: root.glyph
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        source: "../icons/search.svg"
        size: 18
        tint: Config.secondaryTextColor
    }

    ToolButton {
        id: clear

        objectName: "searchClear"
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        visible: root.text !== ""
        // The x's SVG in the theme's ink (Material tints it with its
        // foreground); the text is only its name, for accessibility.
        text: qsTr("Clear")
        display: AbstractButton.IconOnly
        icon.source: "../icons/x.svg"
        icon.width: 18
        icon.height: 18
        Material.foreground: Config.secondaryColor
        onClicked: root.clear()
    }
}
