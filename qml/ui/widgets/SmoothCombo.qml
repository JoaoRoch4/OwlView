// SPDX-License-Identifier: BSD-3-Clause
//
// A copy of owl-stl's src/external/qt/ui/controls/widgets/SmoothCombo.qml
// (OWL_STL_COMMIT of cmake/owl.cmake), with the app's imports and Config for
// Theme: a fix goes to both.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Config
import io.qt.filenameprovider

// Qt's ComboBox in the app's looks (the user, 2026-12-26: "Então faz um favor
// para mim e coloca o combo box na STL"): the choice in a thin outline with a
// chevron, and a tap drops the others in a menu's glass, SmoothMenu's, as the
// settings' rows (SettingsOption). It scrolls when it is taller than the
// window.
//
//   SmoothCombo {
//       model: [qsTr("Off"), "2×", "4×"]
//       currentIndex: owner.samples
//       onActivated: (index) => owner.samples = index
//   }
ComboBox {
    id: control

    // What lies behind the list, for its glass to blur; null over something
    // drawn anew each frame, as AppDialog's.
    property Item backdrop: control.ApplicationWindow.contentItem
    // What kind of window the list is.
    property DrawModal draw: DrawMenu {}
    // The widest of the options met: the list is as wide, and none is cut.
    property real widest: 0
    readonly property real windowHeight: Window.height

    onModelChanged: control.widest = 0

    implicitWidth: 112
    implicitHeight: 40
    leftPadding: 12
    rightPadding: 8
    topPadding: 0
    bottomPadding: 0
    spacing: 4
    font: SmallText.font
    opacity: control.enabled ? 1 : 0.4

    contentItem: Label {
        objectName: control.objectName + "-value"
        text: control.displayText
        color: SmallText.color
        font: SmallText.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Icon {
        x: control.width - width - control.rightPadding
        y: (control.height - height) / 2
        size: 18
        source: "../icons/chevron-down.svg"
        tint: Config.dimTextColor
        rotation: control.popup.visible ? chevronTurn.anim.turn : 0

        Behavior on rotation {
            NumberAnimation {
                id: chevronTurn

                readonly property IconAnim anim: IconAnim {}

                duration: chevronTurn.anim.duration
            }
        }
    }

    background: Rectangle {
        radius: 6
        color: control.pressed ? Config.currentLineColor : "transparent"
        border.width: 1
        border.color: control.popup.visible || control.visualFocus ? Config.highlightColor
                                                                   : Config.ash500
    }

    delegate: SettingsOption {
        id: option

        required property int index

        // "<the combo's objectName>-<index>", for the screen tests.
        objectName: control.objectName + "-" + option.index
        width: ListView.view.width
        leftPadding: 12
        rightPadding: 16
        onImplicitWidthChanged: control.widest = Math.max(control.widest, option.implicitWidth)
        Component.onCompleted: control.widest = Math.max(control.widest, option.implicitWidth)
        text: control.textAt(option.index)
        chosen: option.index === control.currentIndex
        highlighted: option.index === control.highlightedIndex
    }

    popup: Popup {
        id: list

        // Under the combo, over it where there is no room (margins).
        y: control.height + 4
        // From the combo's right end, where a settings row has it.
        x: control.width - list.width
        width: Math.max(control.width, Math.ceil(control.widest))
        height: Math.min(list.contentHeight + list.topPadding + list.bottomPadding,
                         control.windowHeight - list.topMargin - list.bottomMargin)
        margins: 12
        topPadding: 8
        bottomPadding: 8
        leftPadding: 0
        rightPadding: 0
        transformOrigin: Item.Top
        // As SmoothMenu: a touch outside only closes it, and it lets go as it
        // starts to close.
        modal: !list.visible || control.draw.open
        dim: false
        onAboutToShow: control.draw.open = true
        onAboutToHide: control.draw.letGo()

        background: GlassSurface {
            draw: control.draw
            still: list.opened
            backdrop: control.backdrop
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.delegateModel
            currentIndex: control.highlightedIndex
            interactive: contentHeight > height
            boundsBehavior: Flickable.DragAndOvershootBounds
            flickDeceleration: Config.flickDeceleration
            maximumFlickVelocity: Config.flickVelocity

            ScrollIndicator.vertical: ScrollIndicator {}
        }
    }
}
