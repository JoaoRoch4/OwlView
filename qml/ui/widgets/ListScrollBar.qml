// SPDX-License-Identifier: BSD-3-Clause

import QtQuick.Controls.Material
import io.qt.filenameprovider

// The bar at a long list's right edge, to drag it far at once: only when
// Settings → Appearance asks for it (AutorTodo: "scrollbar opcional").
ScrollBar {
    objectName: "listScrollBar"
    policy: Preferences.scrollBar ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
    interactive: true
    minimumSize: 0.08
}
