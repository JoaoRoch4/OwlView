// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// One item of a drawer in the List view: a 64 × 40 thumbnail with the whole
// picture in it, the playing bars, the name (and a detail line under it, for
// the downloads), the file type, the length and one button. The playlist's
// lines also have a ≡ handle that drags the entry elsewhere (reordering).
//
// A tap passes on (tapped, or actionClicked on the button); a hold on a
// video's thumbnail previews its scenes, elsewhere it asks for the item menu
// (held).
Item {
    id: root

    property url mediaSource
    property url thumbnailUrl
    property ScenePreview preview: null
    property bool previewable: false
    property url icon
    property string fileType
    property string durationText
    property string label
    // A second line (a download's progress or error); empty for none.
    property string detailText
    property color detailColor: CaptionText.color
    // A download's progress, 0 to 1, as a line along the bottom; -1 none.
    property real progressValue: -1
    property bool current: false
    // The button's icon (icons/<name>.svg): "x", "plus", "check",
    // "rotate-ccw", "play" or "pause"; empty for no button.
    property string actionIcon
    // Not a file on the phone (a link): the history marks it with a globe.
    property bool online: false
    // Has the square that ticks it (Selection): the file browser's.
    property bool pickable: false
    // The ≡ handle (the playlist, not while searching).
    property bool handle: false
    property bool handleEnabled: true
    readonly property bool dragging: handleDrag.active
    // How far the handle has been dragged, while it is.
    property real dragDistance: 0

    signal tapped()
    signal held(real x, real y)
    signal actionClicked()
    // The handle let go dragDistance away from where it started.
    signal dropped(real distance)

    implicitHeight: detailText !== "" ? 52 : 48
    z: dragging ? 2 : 0

    transform: Translate {
        y: root.dragging ? root.dragDistance : 0
    }

    function pressedOn(item: Item, x: real, y: real): bool {
        return item.visible && item.contains(item.mapFromItem(root, x, y))
    }

    Rectangle {
        anchors.fill: parent
        radius: 6
        color: root.current ? Config.currentLineColor : "transparent"
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: root.handle ? 0 : 4
        spacing: 10

        Item {
            id: handleLabel

            objectName: "lineHandle"
            visible: root.handle
            enabled: root.handleEnabled
            opacity: root.handleEnabled ? 1 : 0.3
            Layout.preferredWidth: 28
            Layout.fillHeight: true

            Icon {
                anchors.centerIn: parent
                source: "../icons/drag-handle.svg"
                size: 20
                tint: Config.dimTextColor
            }

            DragHandler {
                id: handleDrag

                target: null
                xAxis.enabled: false
                // The ≡ keeps the finger: the list around it would otherwise
                // take a drag that leans a little for a scroll.
                grabPermissions: PointerHandler.CanTakeOverFromAnything
                onActiveChanged: {
                    if (active) {
                        root.dragDistance = 0
                        return
                    }
                    root.dropped(root.dragDistance)
                }
                onActiveTranslationChanged: {
                    if (active)
                        root.dragDistance = activeTranslation.y
                }
            }
        }

        SceneThumbnail {
            id: picture

            Layout.preferredWidth: 64
            Layout.preferredHeight: 40
            radius: 4
            source: root.mediaSource
            thumbnail: root.thumbnailUrl
            preview: root.preview
            previewEnabled: root.previewable
                            && !(tap.pressed && pick.pressed(root, tap.point.pressPosition.x,
                                                             tap.point.pressPosition.y))
            // A rub spans the line, not the 64 dp picture.
            rubArea: root
            icon: root.icon
            iconSize: 36
            extension: root.fileType
            fillMode: Image.PreserveAspectFit

            PickBox {
                id: pick

                source: root.mediaSource
                visible: root.pickable
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: 2
            }
        }

        EqualizerBars {
            visible: root.current
        }

        Icon {
            objectName: "onlineBadge"
            visible: root.online
            source: "../icons/globe.svg"
            size: 14
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Label {
                objectName: "lineLabel"
                Layout.fillWidth: true
                text: FileNames.shown(root.label)
                color: root.current ? SmallText.color : SmallText.dimColor
                font: SmallText.font
                elide: FileNames.elide
            }

            Label {
                Layout.fillWidth: true
                visible: root.detailText !== ""
                text: root.detailText
                color: root.detailColor
                font: CaptionText.font
                elide: Text.ElideRight
            }
        }

        Label {
            visible: root.fileType !== ""
            text: root.fileType.toUpperCase()
            color: CaptionText.color
            font: CaptionText.font
        }

        Label {
            Layout.preferredWidth: 44
            text: root.durationText
            color: FigureText.color
            font: FigureText.font
            horizontalAlignment: Text.AlignRight
        }

        Item {
            id: actionLabel

            objectName: "tileAction"

            // Which one it shows, for the tests.
            readonly property string icon: root.actionIcon

            visible: root.actionIcon !== ""
            Layout.preferredWidth: 36
            Layout.fillHeight: true

            Icon {
                anchors.centerIn: parent
                source: root.actionIcon !== "" ? "../icons/" + root.actionIcon + ".svg" : ""
                size: root.actionIcon === "x" ? 16 : 20
            }
        }
    }

    Rectangle {
        visible: root.progressValue >= 0
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        width: parent.width * Math.max(0, root.progressValue)
        height: 3
        color: Config.highlightColor
    }

    // A scene preview shown during this press: its release isn't a tap.
    property bool previewed: false

    Connections {
        target: picture

        function onPreviewingChanged() {
            if (picture.previewing)
                root.previewed = true
        }
    }

    TapHandler {
        id: tap

        longPressThreshold: Preferences.holdSeconds
        onPressedChanged: {
            if (pressed)
                root.previewed = false
        }
        onTapped: (eventPoint) => {
            if (root.previewed)
                return
            const x = eventPoint.position.x
            const y = eventPoint.position.y
            if (root.pressedOn(handleLabel, x, y))
                return
            if (root.pressedOn(actionLabel, x, y))
                root.actionClicked()
            else if (root.pickable && (Selection.active || pick.pressed(root, x, y)))
                Selection.toggle(root.mediaSource)
            else
                root.tapped()
        }
        onLongPressed: {
            const x = point.pressPosition.x
            const y = point.pressPosition.y
            if (root.pressedOn(handleLabel, x, y) || root.pressedOn(actionLabel, x, y)
                    || pick.pressed(root, x, y)
                    || (root.previewable && root.pressedOn(picture, x, y))) {
                return
            }
            root.held(x, y)
        }
    }
}
