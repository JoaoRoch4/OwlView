// SPDX-License-Identifier: BSD-3-Clause

#include "immersive.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

void applyImmersive([[maybe_unused]] bool on) {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  QJniObject::callStaticMethod<void>(
      "com/example/qtmediaplayer/FullScreen", "set",
      "(Landroid/app/Activity;Z)V",
      QNativeInterface::QAndroidApplication::context().object(),
      static_cast<jboolean>(on));
  env.checkAndClearExceptions();
#endif
}
