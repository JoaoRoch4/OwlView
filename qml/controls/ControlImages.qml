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
    // drawn here, but full-screen (Phosphor Duotone, MIT).
    function barIcon(name: string): url {
        return Qt.resolvedUrl("icons/bar/" + name + ".svg")
    }
}
