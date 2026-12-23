// Copyright (C) 2022 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma Singleton
import QtQml

QtObject {
    // icons/X.svg, drawn in white: Icon and BarButton paint it for the theme
    // (Config.paintIcon).
    function plainIconSource(fileName: string): url {
        return Qt.resolvedUrl("icons/" + fileName + ".svg")
    }

    // The playback bar's own set (icons/bar/), white or blue and purple:
    // Lucide's strokes (ISC), and play, pause, previous and next drawn here.
    function barIcon(name: string): url {
        return Qt.resolvedUrl("icons/bar/" + name + ".svg")
    }
}
