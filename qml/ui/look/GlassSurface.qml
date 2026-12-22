// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Shapes
import io.qt.filenameprovider

// Draws a window of the app as the Vulkanic Ashes' frosted glass
// (2026-11-20), the one place that does (the user's request of 2026-11-23:
// "sem mais cada janela uma classe isolada"). What it looks like is all
// draw's, a kind of DrawWindows (DrawDialog, DrawMenu, DrawPanel, DrawBar,
// C++: src/drawwindows.h): its shadow, what is behind blurred
// (glass-blur), its tint, as translucent as Settings → Appearance's slider
// says, the light, the sheen (gradient-glass-sheen), the frosting's grain
// (gradient-glass-grain) and the lit edges (shadow-glass-edge). The light,
// the sheen and the lit edges come from the app's one lamp (Lamp, C++:
// the top right corner, 2026-11-28), and the shadow falls away from it
// (draw.shadowOffset, Shadow). A dialog or a menu takes one as its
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

    // A window that stands still over a still screen (an open dialog or
    // menu): the blur is drawn once and kept, not made again each frame,
    // which cost more than the window itself while its list scrolled (the
    // user, 2026-12-22: "aquela janela é super lenta"). A change of size, a
    // rotation or the keyboard, runs it again for a moment.
    property bool still: false
    readonly property bool running: root.blurred && (!root.still || settle.running)

    readonly property real radius: root.draw.radius
    // The lamp on this window (C++: every sum is Render's): its light from
    // above (draw's colour and reach), its sheen, its lit side edge.
    readonly property Light light: Light {
        size: Qt.size(root.width, root.height)
        reach: root.draw.lightReach
        color: root.draw.lightColor
    }
    readonly property Sheen sheenLight: Sheen {
        size: Qt.size(root.width, root.height)
    }
    readonly property Glow glow: Glow {}
    readonly property real reach: root.draw.reach
    readonly property bool blurred: root.draw.blurs && root.backdrop !== null
                                    && root.shown > 0 && root.visible
                                    && root.width > 0 && root.height > 0

    // Its shadow, a real one's range from how high the window stands
    // (draw.depth): the contact shade and the cast one, away from the lamp.
    ShadowCast {
        anchors.fill: parent
        draw: root.draw
        radius: root.radius
        shown: root.shown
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
        live: root.running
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

    onWidthChanged: root.settleAgain()
    onHeightChanged: root.settleAgain()

    function settleAgain(): void {
        if (root.still)
            settle.restart()
    }

    Timer {
        id: settle

        interval: 300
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
        enabled: root.running

        function onAfterAnimating(): void {
            root.place()
        }
    }

    // The blur's Gaussian, in texels of the quarter-size capture (4 dp
    // each): sigma 14 dp, the one closest to MultiEffect's blur at blurMax
    // reach (64), measured against it on tst_ui_glass's stripes (44 dB;
    // 12 dp gave 36, 16 gave 41, 21 gave 37). The user, 2026-12-20:
    // "Desfoque próprio, mesmo raio".
    readonly property real blurSigma: 14 / 4

    // Across: a pass at the capture's quarter size, kept in a texture.
    ShaderEffect {
        id: across

        x: -root.reach
        y: -root.reach
        width: root.width + 2 * root.reach
        height: root.height + 2 * root.reach
        visible: root.blurred
        property Item source: behind
        property size texel: Qt.size(1 / behind.textureSize.width, 0)
        property real sigma: root.blurSigma
        fragmentShader: "shaders/glassblurh.frag.qsb"
    }

    ShaderEffectSource {
        id: acrossTexture

        visible: false
        sourceItem: root.blurred ? across : null
        hideSource: true
        live: root.running
        textureSize: behind.textureSize
    }

    // Down, on the screen: the rest of the blur, the saturation, and only
    // the window's own shape (its corners) of the wider capture.
    ShaderEffect {
        id: blur

        objectName: "glassBlur"
        x: -root.reach
        y: -root.reach
        width: root.width + 2 * root.reach
        height: root.height + 2 * root.reach
        visible: root.blurred
        opacity: root.shown
        property Item source: acrossTexture
        property size texel: Qt.size(0, 1 / acrossTexture.textureSize.height)
        property real sigma: root.blurSigma
        property real saturation: root.draw.saturation
        property size itemSize: Qt.size(blur.width, blur.height)
        property rect bounds: Qt.rect(root.reach, root.reach, root.width, root.height)
        property real radius: root.radius
        property real feather: 1
        fragmentShader: "shaders/glassblurv.frag.qsb"
    }

    // The surface: the window's tone, as translucent as the slider says.
    Rectangle {
        objectName: "glassTint"
        anchors.fill: parent
        radius: root.radius
        color: root.draw.tint
    }

    // Lit from above (gradient-dialog, gradient-panel): Light.band of it
    // along the whole top, gone lightReach down, and the rest from the
    // lamp's corner, gone lightReach along its way, so the top is lit end
    // to end and most toward the lamp.
    Rectangle {
        objectName: "glassTopLight"
        anchors.fill: parent
        visible: root.draw.lit && root.draw.lightReach > 0
        radius: root.radius
        opacity: root.shown
        gradient: Gradient {
            GradientStop { position: 0; color: root.light.bandColor }
            GradientStop {
                position: root.light.bandEnd
                color: root.light.clearColor
            }
        }
    }

    Shape {
        objectName: "glassLight"
        anchors.fill: parent
        visible: root.draw.lit && root.draw.lightReach > 0
        opacity: root.shown
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeWidth: -1
            fillGradient: LinearGradient {
                x1: root.light.start.x
                y1: root.light.start.y
                x2: root.light.end.x
                y2: root.light.end.y

                GradientStop { position: 0; color: root.light.cornerColor }
                GradientStop { position: 1; color: root.light.clearColor }
            }
            PathRectangle {
                width: root.width
                height: root.height
                radius: root.radius
            }
        }
    }

    // The sheen: white light from the lamp's corner (draw.sheen's stops).
    Shape {
        objectName: "glassSheen"
        anchors.fill: parent
        visible: root.draw.lit
        opacity: root.shown
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeWidth: -1
            fillGradient: LinearGradient {
                x1: root.sheenLight.start.x
                y1: root.sheenLight.start.y
                x2: root.sheenLight.end.x
                y2: root.sheenLight.end.y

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
        objectName: "glassGrain"
        anchors.fill: parent
        visible: root.draw.glass
        opacity: root.shown
        source: "../icons/glass-grain.svg"
        fillMode: Image.Tile
        smooth: false
    }

    // The lit edges, the top and the lamp's side (Glow: the right), where
    // the light comes from (clear of the corners).
    Rectangle {
        objectName: "glassTopEdge"
        visible: root.draw.lit
        x: root.radius
        width: parent.width - 2 * root.radius
        height: 1
        opacity: root.shown
        color: root.draw.edgeColor
    }

    Rectangle {
        objectName: "glassSideEdge"
        visible: root.draw.lit
        x: root.glow.rightEdge ? root.width - 1 : 0
        y: root.radius
        width: 1
        height: parent.height - 2 * root.radius
        opacity: root.shown
        color: root.draw.edgeColor
    }
}
