// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// A video's thumbnail over the frame until its first frame (VideoCover), and
// what Preloader asks ahead of a swipe, as the same component so QML's
// pixmap cache finds it again. No size asked: ThumbService's default (640
// px), already made for the lists, not a page the screen's size.
Image {
    fillMode: Image.PreserveAspectFit
    asynchronous: true
}
