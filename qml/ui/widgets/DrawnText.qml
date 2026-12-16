// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import io.qt.filenameprovider

// A text drawn as one of DrawText's kinds (the user's request of
// 2026-11-29: "no qml só passa a variável"): DrawnText { look: BodyText },
// and every value comes from C++ (TextValues' tables): the font, the
// colour, the opacity, the links' colour, the mark behind it and the
// shadow. As the theme changes the kind says so, and the text is drawn
// again.
//
// Plain text by default (a file's name is never markup); a text made of
// the kind's pieces (look.inBold(…), look.inLink(…)) says
// textFormat: Text.StyledText. A tap on a link opens it outside the app.
Text {
    id: root

    required property DrawText look

    font: root.look.font
    color: root.look.color
    opacity: root.look.opacity
    linkColor: root.look.linkColor
    lineHeight: root.look.lineHeight
    // Its TrueType curves on the GPU, sharp at any size, or a distance
    // field where its kind says.
    renderType: root.look.vector ? Text.CurveRendering : Text.QtRendering
    textFormat: Text.PlainText
    // The mark's room around the letters.
    padding: root.look.marked ? root.look.markPadding : 0

    onLinkActivated: (link) => Qt.openUrlExternally(link)

    // The mark ("marcado"), behind the letters, with Draw's corners.
    Rectangle {
        objectName: "textMark"
        z: -1
        anchors.fill: parent
        visible: root.look.marked
        color: root.look.markColor
        radius: root.look.radius
    }

    // The shadow of a text standing over a picture (BadgeText): away from
    // the lamp, as every shadow (Draw's, from Render).
    layer.enabled: root.look.depth > 0
    layer.effect: MultiEffect {
        shadowEnabled: true
        shadowColor: root.look.shadowColor
        shadowBlur: 1
        blurMax: Math.max(1, Math.round(root.look.shadowBlur))
        shadowHorizontalOffset: root.look.shadowOffset.x
        shadowVerticalOffset: root.look.shadowOffset.y
    }
}
