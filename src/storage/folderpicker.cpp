// SPDX-License-Identifier: BSD-3-Clause

#include "folderpicker.h"

#ifdef Q_OS_ANDROID
#include <jni.h>

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QMetaObject>
#include <QPointer>
#include <QString>
#include <bit>

#include "addresses.h"
#endif

namespace owl::storage::folderpicker {

#ifdef Q_OS_ANDROID
namespace {

/** android/src/com/rocha/owlview/TreePicker.kt. */
constexpr char kPicker[] = OWL_JNI_CLASS("TreePicker");

/** The one waiting for the picker's answer, and what to call. */
QPointer<QObject> waiting;
Picked waiting_picked = nullptr;

/** TreePicker.picked(int, String), on Android's main thread. */
void onPicked(JNIEnv* /*env*/, jclass /*picker*/, jint purpose, jstring uri) {
  const QString tree = QJniObject(uri).toString();
  QMetaObject::invokeMethod(
      QCoreApplication::instance(),
      [purpose, tree] {
        if (waiting && waiting_picked) waiting_picked(waiting, purpose, tree);
      },
      Qt::QueuedConnection);
}

}  // namespace
#endif

void pick(QObject* target, int purpose, Picked picked) {
#ifdef Q_OS_ANDROID
  static const bool registered = [] {
    QJniEnvironment env;
    // JNI's void*.
    auto* const native = std::bit_cast<void*>(&onPicked);
    return env.registerNativeMethods(
        kPicker, {{"picked", "(ILjava/lang/String;)V", native}});
  }();
  Q_UNUSED(registered)
  waiting = target;
  waiting_picked = picked;
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([purpose] {
    QJniEnvironment env;
    const QJniObject activity(
        QNativeInterface::QAndroidApplication::context().object());
    QJniObject intent("android/content/Intent");
    intent.callObjectMethod(
        "setClassName",
        "(Landroid/content/Context;Ljava/lang/String;)Landroid/content/Intent;",
        activity.object(),
        QJniObject::fromString(QStringLiteral(OWL_JAVA_CLASS("TreePicker")))
            .object<jstring>());
    intent.callObjectMethod(
        "putExtra", "(Ljava/lang/String;I)Landroid/content/Intent;",
        QJniObject::fromString(QStringLiteral("purpose")).object<jstring>(),
        static_cast<jint>(purpose));
    activity.callMethod<void>("startActivity", "(Landroid/content/Intent;)V",
                              intent.object());
    env.checkAndClearExceptions();
  });
#else
  Q_UNUSED(target)
  Q_UNUSED(purpose)
  Q_UNUSED(picked)
#endif
}

}  // namespace owl::storage::folderpicker
