// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import io.qt.filenameprovider

// Draws a window of the app as the Vulkanic Ashes' frosted glass
// (2026-11-20), the one place that does (the user's request of 2026-11-23:
// "sem mais cada janela uma classe isolada"). What it looks like is all
// draw's, a kind of DrawWindows (DrawDialog, DrawMenu, DrawPanel, DrawBar,
// C++: src/drawwindows.h): its shadow, what is behind blurred
// (glass-blur), its tint, as translucent as Settings → Appearance's slider
// says, the light from the top, the sheen from the top-left
// (gradient-glass-sheen), the frosting's grain (gradient-glass-grain) and
// the lit edges (shadow-glass-edge). A dialog or a menu takes one as its
// background; a drawer, the settings and the bars lie on one.
//
// The blur renders what is behind once more each frame: it only runs while
// the window shows and something is behind it, at a quarter of the size,
// over the window's own surface (an opaque base: the sharp backdrop stays
// drawn under the window, and the blur keeps its alpha). The window's exit
// (shown, 1 to 0) takes the blur, sheen and edges with it.
Item {
    id: root

    // What it looks like.
    required property DrawWindows draw
    // What lies behind the window: never this item nor one holding it (it
    // would capture itself).
    property Item backdrop: null
    // The window's own place: 1 shown, 0 gone.
    property real shown: 1

    readonly property real radius: root.draw.radius
    readonly property real reach: root.draw.reach
    readonly property bool blurred: root.draw.blurs && root.backdrop !== null
                                    && root.shown > 0 && root.visible
                                    && root.width > 0 && root.height > 0

    // Its shadow, falling away from the light.
    RectangularShadow {
        anchors.fill: parent
        visible: root.draw.shadowBlur > 0
        offset.x: root.draw.shadowOffset.x
        offset.y: root.draw.shadowOffset.y
        blur: root.draw.shadowBlur
        spread: root.draw.shadowSpread
        radius: root.radius
        color: root.draw.shadowColor
        opacity: root.shown
    }

    // The window's surface under the blur (the sharp backdrop would show
    // through wherever it was transparent: 2026-11-23, "o vidro não
    // desfoca").
    Rectangle {
        anchors.fill: parent
        visible: root.blurred
        radius: root.radius
        opacity: root.shown
        color: root.draw.baseColor
    }

    // What of the backdrop lies under the window, and reach px around it.
    ShaderEffectSource {
        id: behind

        objectName: "glassBehind"
        visible: false
        sourceItem: root.blurred ? root.backdrop : null
        live: root.blurred
        hideSource: false
        textureSize: Qt.size(Math.max(1, Math.ceil(blur.width / 4)),
                             Math.max(1, Math.ceil(blur.height / 4)))
    }

    // Placed again before each frame the window draws while the blur runs,
    // since the window can move (a drawer sliding, the rail widening): the
    // window's afterAnimating, not a FrameAnimation, which never ticked under
    // the drawers' glass and left it capturing nothing (2026-11-23).
    function place(): void {
        behind.sourceRect = HitTest.rectIn(root, root.backdrop, root.reach)
    }

    onBlurredChanged: {
        if (root.blurred)
            root.place()
    }
    Component.onCompleted: {
        if (root.blurred)
            root.place()
    }

    Connections {
        target: root.Window.window
        enabled: root.blurred

        function onAfterAnimating(): void {
            root.place()
        }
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
        saturation: root.draw.saturation
        opacity: root.shown
        // Only the window's own shape (and corners) of the wider blur.
        maskEnabled: true
        maskSource: corners
        maskThresholdMin: 0.5
        maskSpreadAtMin: 0.2
    }

    // The blur's mask: the window's shape, inside the blur's margin. Always
    // a layer: made again each time the blur came back (a drawer opening,
    // the glass switched off and on in Settings), the blur kept the old
    // layer's texture and drew nothing until the app restarted (2026-11-23,
    // the user: "se você desabilitar os painéis de vidro e habilitar de novo
    // eles perdem a transparência"; tst_ui_glass theBlurShowsWhatIsBehind).
    // At a quarter of the size, as the blur: the mask's edge is soft anyway.
    Item {
        id: corners

        anchors.fill: blur
        visible: false
        layer.enabled: true
        layer.textureSize: Qt.size(Math.max(1, Math.ceil(corners.width / 4)),
                                   Math.max(1, Math.ceil(corners.height / 4)))

        Rectangle {
            x: root.reach
            y: root.reach
            width: root.width
            height: root.height
            radius: root.radius
            color: "white"
        }
    }

    // The surface: the window's tone, as translucent as the slider says.
    Rectangle {
        objectName: "glassTint"
        anchors.fill: parent
        radius: root.radius
        color: root.draw.tint
    }

    // Lit from the top (gradient-dialog, gradient-panel).
    Rectangle {
        anchors.fill: parent
        visible: root.draw.lightReach > 0
        radius: root.radius
        opacity: root.shown
        gradient: Gradient {
            GradientStop { position: 0; color: root.draw.lightColor }
            GradientStop {
                position: Math.min(1, root.draw.lightReach / Math.max(1, root.height))
                color: Qt.rgba(root.draw.lightColor.r, root.draw.lightColor.g,
                               root.draw.lightColor.b, 0)
            }
        }
    }

    // The sheen: white light from the top-left corner (draw.sheen's stops).
    Shape {
        objectName: "glassSheen"
        anchors.fill: parent
        visible: root.draw.glass
        opacity: root.shown
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeWidth: -1
            fillGradient: LinearGradient {
                x1: 0
                y1: 0
                x2: Math.min(root.width, root.height)
                y2: Math.min(root.width, root.height)

                GradientStop {
                    position: root.draw.sheen[0].position
                    color: root.draw.sheen[0].color
                }
                GradientStop {
                    position: root.draw.sheen[1].position
                    color: root.draw.sheen[1].color
                }
                GradientStop {
                    position: root.draw.sheen[2].position
                    color: root.draw.sheen[2].color
                }
                GradientStop {
                    position: root.draw.sheen[3].position
                    color: root.draw.sheen[3].color
                }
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
        visible: root.draw.glass
        opacity: root.shown
        source: "icons/glass-grain.svg"
        fillMode: Image.Tile
        smooth: false
    }

    // The lit edges, top and left, where the light comes from (clear of
    // the corners).
    Rectangle {
        visible: root.draw.glass
        x: root.radius
        width: parent.width - 2 * root.radius
        height: 1
        opacity: root.shown
        color: root.draw.edgeColor
    }

    Rectangle {
        visible: root.draw.glass
        y: root.radius
        width: 1
        height: parent.height - 2 * root.radius
        opacity: root.shown
        color: root.draw.edgeColor
    }
}
