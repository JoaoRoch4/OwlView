// Copyright (C) 2022 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma Singleton
import QtQml
import Config

QtObject {
    // The theme's variant (Config.iconName).
    function iconSource(fileName: string): url {
        return Qt.resolvedUrl("icons/" + Config.iconName(fileName))
    }

    // An icon on what is dark in both themes (the player, what lies over a
    // picture): always the white X_Dark.svg.
    function darkIconSource(fileName: string): url {
        return Qt.resolvedUrl("icons/" + fileName + "_Dark.svg")
    }

    // The playback bar's own set (icons/bar/), white on the player's dark:
    // Lucide's strokes (ISC), and play, pause, previous and next drawn here.
    function barIcon(name: string): url {
        return Qt.resolvedUrl("icons/bar/" + name + ".svg")
    }

    // An icon with one variant only: X.svg.
    function plainIconSource(fileName: string): url {
        return Qt.resolvedUrl("icons/" + fileName + ".svg")
    }
}
