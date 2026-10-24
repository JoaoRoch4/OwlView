// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import Config

// A home screen section's title (README §0): 13 dp, medium, in capitals,
// spaced out (0.06 em), grey.
Label {
    color: Config.secondaryTextColor
    font.pixelSize: 13
    font.weight: Font.Medium
    font.capitalization: Font.AllUppercase
    font.letterSpacing: 0.78
}
