// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// A drawer's view button, after Sort: each tap moves its list to the next
// view (TileLayout.nextMode), Large, Medium, Small, List, with Lucide's icon
// for it.
HeaderButton {
    id: control

    required property TileLayout layout

    source: layout.mode === TileLayout.Medium ? "icons/grid-2x2.svg"
          : layout.mode === TileLayout.Small ? "icons/grid-3x3.svg"
          : layout.mode === TileLayout.List ? "icons/list.svg"
                                            : "icons/square.svg"
    onClicked: control.layout.nextMode()
}
