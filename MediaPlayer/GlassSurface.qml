// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import Config
import io.qt.filenameprovider

// A panel's frosted glass (the Vulkanic Ashes, 2026-11-20): what lies
// behind it, blurred (glass-blur); the translucent surface (tint); the
// light from the top-left caught as a sheen (gradient-glass-sheen) and a
// lit edge (shadow-glass-edge); the frosting's grain (gradient-glass-grain).
// The rail, Home's top line and the drawers lie on one. Settings →
// Appearance switches the glass off (the opaque surface instead) or only
// its blur, which renders what is behind once more each frame: so the blur
// only runs while the panel shows and something is behind it, at a quarter
// of the size (the same look at this radius, a sixteenth of the work), over
// the window's own surface (an opaque base, or the sharp backdrop shows).
// The panel's exit (shown, 1 to 0) takes the blur, sheen and edge with it.
Item {
    id: root

    // What lies behind the panel: never this item nor one holding it (it
    // would capture itself).
    property Item backdrop: null
    property color tint: Config.drawerGlassColor
    // The surface with the glass switched off.
    property color opaqueColor: Config.drawerColor
    // The panel's own place: 1 shown, 0 gone.
    property real shown: 1
    // Its corners (a menu's 4, a dialog's 16): the surface, the sheen and
    // the blur keep inside them.
    property real radius: 0

    readonly property bool glass: Preferences.glass
    readonly property bool blurred: glass && Preferences.glassBlur && backdrop !== null
                                    && shown > 0 && visible && width > 0 && height > 0

    // How far the blur reaches, in px. The backdrop is captured this far
    // past the panel's sides, so its edges blur what lies around them, not
    // the void past the capture (2026-11-23: a header 60 px tall, blurred
    // with the void at 32 px, came out mostly see-through, the thumbnails
    // under it sharp); 64, not 32: at 32 stripes 40 px apart still showed
    // (contrast 53 → 33 under the glass, measured natively; 64: 6).
    readonly property real reach: 64

    // The window's surface under the blur: the sharp backdrop stays drawn
    // under the panel (the capture can't hide it), and the blur keeps its
    // alpha, so wherever the backdrop was transparent (between thumbnails,
    // around text) it showed through sharp (2026-11-23: "o vidro não
    // desfoca"; tst_ui_glass theBlurSoftensWhatIsBehind).
    Rectangle {
        anchors.fill: parent
        visible: root.blurred
        radius: root.radius
        opacity: root.shown
        color: Config.mainColor
    }

    // What of the backdrop lies under the panel, and reach px around it,
    // each frame while it can move (a drawer sliding, the rail widening).
    ShaderEffectSource {
        id: behind

        visible: false
        sourceItem: root.blurred ? root.backdrop : null
        live: root.blurred
        hideSource: false
        textureSize: Qt.size(Math.max(1, Math.ceil(blur.width / 4)),
                             Math.max(1, Math.ceil(blur.height / 4)))
    }

    FrameAnimation {
        running: root.blurred
        onTriggered: behind.sourceRect = HitTest.rectIn(root, root.backdrop, root.reach)
    }

    MultiEffect {
        id: blur

        objectName: "glassBlur"
        x: -root.reach
        y: -root.reach
        width: root.width + 2 * root.reach
        height: root.height + 2 * root.reach
        visible: root.blurred
        source: behind
        // The margin is captured above; the effect's own would spill the
        // blur past it.
        autoPaddingEnabled: false
        blurEnabled: true
        blur: 1
        blurMax: root.reach
        saturation: 0.4
        opacity: root.shown
        // Only the panel's own shape (and corners) of the wider blur.
        maskEnabled: true
        maskSource: corners
        maskThresholdMin: 0.5
        maskSpreadAtMin: 0.2
    }

    // The blur's mask: the panel's rounded shape, inside the blur's margin.
    Item {
        id: corners

        anchors.fill: blur
        visible: false
        layer.enabled: root.blurred

        Rectangle {
            x: root.reach
            y: root.reach
            width: root.width
            height: root.height
            radius: root.radius
            color: "white"
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: root.glass ? root.tint : root.opaqueColor
    }

    // The sheen: white light from the top-left corner, gone by 65 % of the
    // diagonal.
    Shape {
        objectName: "glassSheen"
        anchors.fill: parent
        visible: root.glass
        opacity: root.shown
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeWidth: -1
            fillGradient: LinearGradient {
                x1: 0
                y1: 0
                x2: Math.min(root.width, root.height)
                y2: Math.min(root.width, root.height)

                GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.075) }
                GradientStop { position: 0.22; color: Qt.rgba(1, 1, 1, 0.03) }
                GradientStop { position: 0.45; color: Qt.rgba(1, 1, 1, 0.008) }
                GradientStop { position: 0.65; color: Qt.rgba(1, 1, 1, 0) }
            }
            PathRectangle {
                width: root.width
                height: root.height
                radius: root.radius
            }
        }
    }

    // The frosting: 1 px lines on the diagonal every 4 px.
    Image {
        anchors.fill: parent
        visible: root.glass
        opacity: root.shown
        source: "icons/glass-grain.svg"
        fillMode: Image.Tile
        smooth: false
    }

    // The lit edges, top and left, where the light comes from (clear of
    // the corners).
    Rectangle {
        visible: root.glass
        x: root.radius
        width: parent.width - 2 * root.radius
        height: 1
        opacity: root.shown
        color: Qt.rgba(1, 1, 1, 0.06)
    }

    Rectangle {
        visible: root.glass
        y: root.radius
        width: 1
        height: parent.height - 2 * root.radius
        opacity: root.shown
        color: Qt.rgba(1, 1, 1, 0.06)
    }
}
