// Copyright (C) 2022 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

pragma Singleton
import QtQml
import io.qt.filenameprovider

QtObject {
    // What stands for a file with no picture (icons/types/), by its extension
    // or its kind: FileIcons (C++) says which.
    function fileIcon(extension: string, kind: int): url {
        return Qt.resolvedUrl("../icons/types/" + FileIcons.nameOf(extension, kind) + ".svg")
    }

    // An icon with one variant only: X.svg.
    function plainIconSource(fileName: string): url {
        return Qt.resolvedUrl("../icons/" + fileName + ".svg")
    }
}
