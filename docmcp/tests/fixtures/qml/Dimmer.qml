// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick

// A dimmer for the lamp. It shows the level.
Item {
    id: root

    // The lamp it dims.
    required property QtObject lamp
    // How far down, 0 to 1.
    property real amount: 0.5 // Half by default.
    readonly property bool dark: root.amount > 0.9
    property alias knob: knobItem

    // The user let go at level.
    signal released(int level)

    // The level as text ("50 %").
    function label(level : int) : string {
        if (level > 100) {
            return "{full}";
        }
        return level + " %";
    }

    enum Mode { Off, On }

    component Knob: Rectangle {
        property int inner: 1
    }

    Rectangle {
        id: knobItem
        property int notMine: 2
    }
}
