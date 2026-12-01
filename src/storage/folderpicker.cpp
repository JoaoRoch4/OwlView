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
#endif

namespace folderpicker {

#ifdef Q_OS_ANDROID
namespace {

/** android/src/com/example/qtmediaplayer/TreePicker.kt. */
constexpr char kPicker[] = "com/example/qtmediaplayer/TreePicker";

/** The one waiting for the picker's answer. */
QPointer<DownloadManager> waiting;

/** TreePicker.picked(int, String), on Android's main thread. */
void onPicked(JNIEnv* /*env*/, jclass /*picker*/, jint purpose, jstring uri) {
  const QString tree = QJniObject(uri).toString();
  QMetaObject::invokeMethod(
      QCoreApplication::instance(),
      [purpose, tree] {
        if (waiting) {
          waiting->setFolderFromTree(
              static_cast<DownloadManager::FolderKind>(purpose), tree);
        }
      },
      Qt::QueuedConnection);
}

}  // namespace
#endif

void pick(DownloadManager* target, DownloadManager::FolderKind kind) {
#ifdef Q_OS_ANDROID
  static const bool registered = [] {
    QJniEnvironment env;
    // JNI's void*.
    auto* const picked = std::bit_cast<void*>(&onPicked);
    return env.registerNativeMethods(
        kPicker, {{"picked", "(ILjava/lang/String;)V", picked}});
  }();
  Q_UNUSED(registered)
  waiting = target;
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([kind] {
    QJniEnvironment env;
    const QJniObject activity(
        QNativeInterface::QAndroidApplication::context().object());
    QJniObject intent("android/content/Intent");
    intent.callObjectMethod(
        "setClassName",
        "(Landroid/content/Context;Ljava/lang/String;)Landroid/content/Intent;",
        activity.object(),
        QJniObject::fromString(
            QStringLiteral("com.example.qtmediaplayer.TreePicker"))
            .object<jstring>());
    intent.callObjectMethod(
        "putExtra", "(Ljava/lang/String;I)Landroid/content/Intent;",
        QJniObject::fromString(QStringLiteral("purpose")).object<jstring>(),
        static_cast<jint>(kind));
    activity.callMethod<void>("startActivity", "(Landroid/content/Intent;)V",
                              intent.object());
    env.checkAndClearExceptions();
  });
#else
  Q_UNUSED(target)
  Q_UNUSED(kind)
#endif
}

}  // namespace folderpicker
