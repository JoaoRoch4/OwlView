// SPDX-License-Identifier: BSD-3-Clause

#include "progressnotification.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace owl::android::notify {

#ifdef Q_OS_ANDROID
namespace {

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

}  // namespace
#endif

void ProgressNotification::show(const QString& title, const QString& text,
                                int percent) {
  shown_ = true;
  calls_.post([this, title, text, percent] {
#ifdef Q_OS_ANDROID
    const QJniObject title_string = QJniObject::fromString(title);
    const QJniObject text_string = QJniObject::fromString(text);
    if (!on_) {
      QJniObject::callStaticMethod<void>(
          java_class_, "start",
          "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)V",
          context().object(), title_string.object<jstring>(),
          text_string.object<jstring>());
    }
    QJniObject::callStaticMethod<void>(
        java_class_, "update",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;I)V",
        context().object(), title_string.object<jstring>(),
        text_string.object<jstring>(), static_cast<jint>(percent));
#endif
    on_ = true;
  });
}

void ProgressNotification::hide() {
  if (!shown_) return;
  shown_ = false;
  calls_.post([this] {
#ifdef Q_OS_ANDROID
    if (on_) {
      QJniObject::callStaticMethod<void>(java_class_, "stop",
                                         "(Landroid/content/Context;)V",
                                         context().object());
    }
#endif
    on_ = false;
  });
}

}  // namespace owl::android::notify
