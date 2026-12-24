// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// An SVG straight on a picture or on the video, with no ground of its own:
// white in both themes, over a dark copy of itself one step down, which
// keeps it readable on a light picture. No effect on the GPU: a grid has
// dozens (KindBadge).
Item {
    id: root

    property url source
    property int size: 20

    implicitWidth: size
    implicitHeight: size

    Icon {
        x: 1
        y: 1
        source: root.source
        size: root.size
        tint: "#cc121212"
    }

    Icon {
        source: root.source
        size: root.size
        tint: "transparent"
    }
}
