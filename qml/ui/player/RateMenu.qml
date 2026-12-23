// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import MediaControls
import io.qt.filenameprovider

// The playback bar's menu, the speeds (the user, 2026-12-23: "Refaz o menu
// da barra seguindo a estética do app e configs"): the app's menu glass, a
// title, and the settings' own radio rows (SettingsOption). It opens above
// the bar's "1.0x" button; one column in portrait, two in landscape, where a
// phone has no height for eight rows. What it shows and sets is the bar's
// rate, as Settings → Playback → Speed.
Popup {
    id: root

    required property PlaybackControl bar

    // Every menu's kind (SmoothMenu): nothing behind takes a touch, and it
    // lets go as it starts to close (DrawModal::letGo()).
    readonly property DrawMenu draw: DrawMenu {}

    // Opens it above button, the one of the bar that was tapped.
    function openAt(button: Item): void {
        // Through a typed function: what mapToItem returns can't be read in
        // compiled code (PlaybackSeekControl's bubble).
        root.openAbove(button.mapToItem(root.parent, 0, 0), button.width)
    }

    // Above corner, a button's top left, over a button of that width.
    function openAbove(corner: point, width: real): void {
        root.x = root.bar.compact ? corner.x + (width - root.width) / 2 : corner.x
        root.y = corner.y - root.height - 8
        root.open()
    }

    objectName: "rateMenu"
    onAboutToShow: root.draw.open = true
    onAboutToHide: root.draw.letGo()
    modal: !root.visible || root.draw.open
    dim: false
    // Android's Back closes it, not what lies under it.
    focus: true
    // Never past the window's edges.
    margins: 8
    padding: 12

    background: GlassSurface {
        objectName: "rateGlass"
        draw: root.draw
        still: root.opened
        backdrop: root.ApplicationWindow.contentItem
    }

    contentItem: Column {
        spacing: 4

        SectionLabel {
            leftPadding: 4
            bottomPadding: 4
            text: qsTr("Speed")
        }

        Grid {
            flow: Grid.TopToBottom
            rows: root.bar.compact ? root.bar.rates.length
                                   : Math.ceil(root.bar.rates.length / 2)
            columnSpacing: 12

            Repeater {
                model: root.bar.rates

                SettingsOption {
                    id: option

                    required property int index
                    required property real modelData

                    objectName: "rate-" + option.index
                    width: 112
                    text: root.bar.rateLabel(option.modelData)
                    chosen: option.index === root.bar.rateIndex
                    onClicked: {
                        root.bar.rateIndex = option.index
                        root.close()
                    }
                }
            }
        }
    }

    // The phone turned: the button it stood on is another one now.
    Connections {
        target: root.bar

        function onCompactChanged(): void {
            root.close()
        }
    }
}
