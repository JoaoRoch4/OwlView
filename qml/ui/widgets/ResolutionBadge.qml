// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import io.qt.filenameprovider

// A video's resolution over its thumbnail, by the bottom right corner (the
// user, 2026-12-24: "a resolução na miniatura você coloca no canto inferior
// direito"), left of its length: small, with a shadow and no box. Nothing
// while it isn't known. The shadow is the letters' own (Raised), not a
// layer: a grid has dozens.
Label {
    objectName: "resolutionBadge"
    color: BadgeText.color
    font: BadgeText.font
    style: Text.Raised
    styleColor: Qt.rgba(18 / 255, 18 / 255, 18 / 255, 0.8)
}
