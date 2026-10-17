// SPDX-License-Identifier: BSD-3-Clause

#ifndef SYSTEMGESTURES_H
#define SYSTEMGESTURES_H

#include <qqmlregistration.h>

#include <QObject>

// Android's gesture navigation takes a swipe from either side as "back".
// This keeps it off a band of each side edge (View
// .setSystemGestureExclusionRects, Android 10+), where a pull opens the file
// browser or the playlist instead (EdgeDrag.qml). Android honours at most
// 200 dp of height per edge. Nothing elsewhere.
class SystemGestures : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  // The band from top, height tall, width wide on both sides, in the
  // window's units (dp); again after each resize or rotation.
  Q_INVOKABLE void excludeSideBands(qreal top, qreal height, qreal width);
};

#endif  // SYSTEMGESTURES_H
