// SPDX-License-Identifier: BSD-3-Clause

#include "immersive.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include "addresses.h"
#endif

namespace owl::android::screen {

void applyImmersive([[maybe_unused]] bool on) {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  QJniObject::callStaticMethod<void>(
      OWL_JNI_CLASS("FullScreen"), "set", "(Landroid/app/Activity;Z)V",
      QNativeInterface::QAndroidApplication::context().object(),
      static_cast<jboolean>(on));
  env.checkAndClearExceptions();
#endif
}

}  // namespace owl::android::screen
