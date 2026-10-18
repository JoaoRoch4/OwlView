// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import Config

// Three still bars: the entry that is playing.
Row {
    id: root

    // 14 dp high in the feed's bar, 12 elsewhere.
    property bool large: false

    height: large ? 14 : 12
    spacing: 2

    Repeater {
        model: root.large ? [8, 14, 10] : [7, 12, 9]

        Rectangle {
            required property int modelData

            y: root.height - modelData
            width: 3
            height: modelData
            color: Config.highlightColor
        }
    }
}
