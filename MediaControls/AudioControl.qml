// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Layouts

// The volume as a horizontal slider, in the wide layout. It shows volume and
// reports the user's moves, so it stays in step with the vertical one of the
// narrow layout.
Item {
    id: root

    // From 0 to 1.
    property real volume: 1
    signal volumeEdited(real volume)

    Layout.minimumWidth: 50
    Layout.maximumWidth: 200

    RowLayout {
        anchors.fill: root
        spacing: root.width >= 85 ? 10 : 2

        Image {
            visible: root.width >= 85
            source: ControlImages.iconSource("Mute_Icon")
        }

        CustomSlider {
            id: volumeSlider

            to: 100.0
            value: root.volume * 100

            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter

            onMoved: {
                root.volumeEdited(value / 100)
                // Dragging broke the binding: back to following the volume.
                value = Qt.binding(() => root.volume * 100)
            }
        }

        Image {
            source: ControlImages.iconSource("Volume_Icon")
        }
    }
}
