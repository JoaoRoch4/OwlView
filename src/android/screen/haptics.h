// SPDX-License-Identifier: BSD-3-Clause

#ifndef HAPTICS_H
#define HAPTICS_H

#include <qqmlregistration.h>

#include <QObject>

namespace owl::android::screen {

/**
 * The phone's own touch feedback for QML: a short buzz when a hold opens the
 * item menu. Android's View.performHapticFeedback on the window, which
 * follows the system's vibration setting and needs no VIBRATE permission;
 * nothing elsewhere.
 */
class Haptics : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  /** The buzz of a long press (HapticFeedbackConstants.LONG_PRESS). */
  Q_INVOKABLE void longPress();
};

}  // namespace owl::android::screen

#endif  // HAPTICS_H
