// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import io.qt.filenameprovider

// The entries around the one on show, decoded ahead and held, never drawn
// (the user, 2026-12-20: "já pré-carrega a próxima imagem ou vídeo para ela
// não ficar piscando quando você dá swipe"): a swipe finds the next picture
// in QML's pixmap cache and shows it in the same frame, and a video's
// thumbnail ready to cover the frame until its first frame. Neighbours
// (C++) says what; this item is the frame's size, so the pictures are
// decoded as the frame asks them.
Item {
    id: root

    required property Neighbours neighbours

    visible: false

    StagePicture {
        objectName: "nextPicture"
        anchors.fill: parent
        source: root.neighbours.nextPicture
    }
    StagePicture {
        objectName: "previousPicture"
        anchors.fill: parent
        source: root.neighbours.previousPicture
    }
    StageCover {
        objectName: "nextCover"
        anchors.fill: parent
        source: root.neighbours.nextCover
    }
    StageCover {
        objectName: "previousCover"
        anchors.fill: parent
        source: root.neighbours.previousCover
    }
}
