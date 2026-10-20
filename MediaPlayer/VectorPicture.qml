// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.VectorImage

// An SVG as a Qt Quick scene: sharp at any size, its animations playing for as
// long as it shows. A file of its own, loaded by Main.qml's Loader: Termux's Qt
// has no QtQuick.VectorImage, and importing it in Main.qml stopped the whole
// window from loading there (2026-10-20).
VectorImage {
    fillMode: VectorImage.PreserveAspectFit
    preferredRendererType: VectorImage.CurveRenderer
    asynchronous: true
    animations.loops: Animation.Infinite
}
