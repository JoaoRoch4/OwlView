// Copyright (C) 2022 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma Singleton
import QtQml
import Config

QtObject {
    // The theme's variant (Config.iconName).
    function iconSource(fileName: string): url {
        return Qt.resolvedUrl("../icons/" + Config.iconName(fileName))
    }

    // An icon with one variant only: X.svg.
    function plainIconSource(fileName: string): url {
        return Qt.resolvedUrl("../icons/" + fileName + ".svg")
    }
}
