// SPDX-License-Identifier: BSD-3-Clause

#include "notifications.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace owl::android::notify {

void askForNotifications() {
#ifdef Q_OS_ANDROID
  static bool asked = false;
  if (asked || QNativeInterface::QAndroidApplication::sdkVersion() < 33) {
    return;
  }
  asked = true;
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
    const QJniObject activity(
        QNativeInterface::QAndroidApplication::context().object());
    const QJniObject permission =
        QJniObject::fromString("android.permission.POST_NOTIFICATIONS");
    if (activity.callMethod<jint>("checkSelfPermission",
                                  "(Ljava/lang/String;)I",
                                  permission.object<jstring>()) == 0) {
      return;  // PERMISSION_GRANTED.
    }
    QJniEnvironment env;
    const jobjectArray permissions = env->NewObjectArray(
        1, env.findClass("java/lang/String"), permission.object<jstring>());
    activity.callMethod<void>("requestPermissions", "([Ljava/lang/String;I)V",
                              permissions, static_cast<jint>(1));
    env->DeleteLocalRef(permissions);
  });
#endif
}

}  // namespace owl::android::notify
