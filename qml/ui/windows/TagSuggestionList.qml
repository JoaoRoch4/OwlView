// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The tags a search bar suggests for the word being typed (TagSuggestions,
// C++: which ones, when, and the bar's text once one is picked), as a menu's
// glass floating under the bar (docs/design.md's layers: over the list,
// never in its layout). Each row: the tag's name with the `_` shown as a
// space (as the Image Board Helper shows it), its namespace in a chip of
// its tone (Colors.tagColor), how many media have it on the right. A tap
// gives the bar's new text (picked); a drag scrolls and picks nothing. Esc
// (dismiss()) and the bar losing the focus close it, until the text changes.
Item {
    id: root

    required property TagSuggestions suggestions
    // The bar has the focus: without it nothing shows.
    property bool active: false
    // What lies behind, for the glass.
    property Item backdrop: null
    // Closed by Esc for the text as it is.
    property bool dismissed: false
    // The rows on show at most; more scroll.
    property int maxRows: 5
    readonly property real rowHeight: root.Material.menuItemHeight
    readonly property bool shown: root.active && !root.dismissed
                                  && root.suggestions.hints.length > 0

    // The bar's whole text with a tag picked.
    signal picked(text: string)

    function dismiss(): void {
        root.dismissed = true
    }

    visible: root.shown
    height: Math.min(root.suggestions.hints.length, root.maxRows) * root.rowHeight

    // A new word, a new chance: Esc closed it for the old one only.
    Connections {
        target: root.suggestions

        function onTextChanged(): void {
            root.dismissed = false
        }
    }

    GlassSurface {
        anchors.fill: parent
        draw: DrawMenu {}
        backdrop: root.backdrop
    }

    ListView {
        id: hintList

        objectName: "tagHints"
        anchors.fill: parent
        clip: true
        model: root.suggestions.hints
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: Config.flickDeceleration
        maximumFlickVelocity: Config.flickVelocity

        ScrollIndicator.vertical: ScrollIndicator {}

        delegate: ItemDelegate {
            id: hint

            required property tagHint modelData
            required property int index

            objectName: "tagHint-" + hint.index
            width: hintList.width
            height: root.rowHeight
            // The bar keeps the focus (and the keyboard) through the tap.
            focusPolicy: Qt.NoFocus
            leftPadding: 16
            rightPadding: 16
            onClicked: root.picked(root.suggestions.pick(hint.index))

            contentItem: RowLayout {
                spacing: 8

                Label {
                    objectName: "tagHintName"
                    Layout.fillWidth: true
                    text: hint.modelData.name.replace(/_/g, " ")
                    color: BodyText.color
                    font: BodyText.font
                    elide: Text.ElideRight
                }

                // The namespace, in its tone; a general tag has none.
                Rectangle {
                    objectName: "tagHintNamespace"
                    visible: hint.modelData.ns !== ""
                    implicitWidth: nsLabel.implicitWidth + 12
                    implicitHeight: 20
                    radius: 3
                    color: Colors.tagColor(hint.modelData.ns)

                    Label {
                        id: nsLabel

                        anchors.centerIn: parent
                        text: hint.modelData.ns
                        color: TagText.color
                        font: TagText.font
                    }
                }

                Label {
                    objectName: "tagHintUses"
                    text: hint.modelData.uses
                    color: CaptionText.color
                    font: CaptionText.font
                }
            }
        }
    }
}
