// SPDX-License-Identifier: BSD-3-Clause

#ifndef SYSTEMGESTURES_H
#define SYSTEMGESTURES_H

#include <qqmlregistration.h>

#include <QObject>

namespace owl::android::screen {

/**
 * Android's gesture navigation takes a swipe from either side as "back".
 * This keeps it off a band of each side edge (View
 * .setSystemGestureExclusionRects, Android 10+), where a pull opens the file
 * browser or the playlist instead (EdgeDrag.qml). Android honours at most
 * 200 dp of height per edge. Nothing elsewhere. On the home screen only the
 * left one, where a swipe brings its rail back (RailSwipe.qml).
 */
class SystemGestures : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  /**
   * The bands from top, left_height tall on the left side and right_height
   * on the right (0: none there), width wide, in the window's units (dp);
   * again after each resize or rotation.
   */
  Q_INVOKABLE void excludeSideBands(qreal top, qreal left_height,
                                    qreal right_height, qreal width);
};

}  // namespace owl::android::screen

#endif  // SYSTEMGESTURES_H
