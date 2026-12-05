// SPDX-License-Identifier: BSD-3-Clause

#include "haptics.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace owl::android::screen {

void Haptics::longPress() {
#ifdef Q_OS_ANDROID
  // On Android's main thread, as every View call.
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
    QJniEnvironment env;
    const QJniObject window =
        QJniObject(QNativeInterface::QAndroidApplication::context().object())
            .callObjectMethod("getWindow", "()Landroid/view/Window;");
    const QJniObject view =
        window.callObjectMethod("getDecorView", "()Landroid/view/View;");
    if (view.isValid()) {
      // HapticFeedbackConstants.LONG_PRESS.
      view.callMethod<jboolean>("performHapticFeedback", "(I)Z",
                                static_cast<jint>(0));
    }
    env.checkAndClearExceptions();
  });
#endif
}

}  // namespace owl::android::screen

#include "moc_haptics.cpp"  // IWYU pragma: keep
