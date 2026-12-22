// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Window

// A picture as the player's frame shows it: whole, decoded at the frame's
// pixels at most (a camera photo in full would be a texture of tens of MB).
// One component for the frame and for what Preloader decodes ahead of a
// swipe: QML's pixmap cache finds a picture again only by the same address,
// size and options, so the two must not drift apart.
Image {
    fillMode: Image.PreserveAspectFit
    asynchronous: true
    autoTransform: true
    sourceSize.width: width * Screen.devicePixelRatio
    sourceSize.height: height * Screen.devicePixelRatio
}
