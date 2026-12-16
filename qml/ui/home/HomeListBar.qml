// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Layouts

// A home screen list's top line: its title. The order, the view and the
// titles' "i" it held (the user's request, 2026-10-25) went up to the home
// screen's top line, HomeTools (2026-11-19, design B).
RowLayout {
    id: root

    property string title

    spacing: 0

    SectionLabel {
        Layout.fillWidth: true
        text: root.title
        elide: Text.ElideRight
    }
}
