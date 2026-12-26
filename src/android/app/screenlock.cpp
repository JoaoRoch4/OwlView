// SPDX-License-Identifier: BSD-3-Clause

#include "screenlock.h"

#include <QCoreApplication>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <bit>

#include "addresses.h"
#include "applogcalls.h"
#endif

namespace owl::android::app {

namespace {

/** The app has one; the last made, in the tests. */
ScreenLock* lock = nullptr;

#ifdef Q_OS_ANDROID

constexpr char kScreenLock[] = OWL_JNI_CLASS("ScreenLock");

/** ScreenLock.kt's answered(), on Android's main thread. */
void onAnswered(JNIEnv* /*env*/, jclass, jboolean opened) {
  ScreenLock::answer(opened != JNI_FALSE);
}

void askThePhone() {
  static const bool registered = [] {
    QJniEnvironment env;
    // JNI's void*.
    auto* const native = std::bit_cast<void*>(&onAnswered);
    return env.registerNativeMethods(kScreenLock,
                                     {{"answered", "(Z)V", native}});
  }();
  if (!registered) {
    owl::core::applog::warning(owl::core::applog::kAndroid,
                               "lock: ScreenLock.answered() not registered");
    ScreenLock::answer(false);
    return;
  }
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
    QJniEnvironment env;
    QJniObject::callStaticMethod<void>(
        kScreenLock, "ask", "(Landroid/app/Activity;)V",
        QNativeInterface::QAndroidApplication::context().object());
    // Not asked is not opened.
    if (env.checkAndClearExceptions()) ScreenLock::answer(false);
  });
}

#else

void askThePhone() { ScreenLock::answer(true); }

#endif

}  // namespace

ScreenLock::ScreenLock(Asker asker, QObject* parent)
    : QObject(parent), asker_(asker ? asker : &askThePhone) {
  lock = this;
}

ScreenLock::~ScreenLock() {
  if (lock == this) lock = nullptr;
}

void ScreenLock::ask() { asker_(); }

void ScreenLock::answer(bool opened) {
  // At once on the app's own thread; Android's puts it in that one's queue.
  QMetaObject::invokeMethod(
      qApp,
      [opened] {
        if (lock) emit lock->answered(opened);
      },
      Qt::AutoConnection);
}

}  // namespace owl::android::app

#include "moc_screenlock.cpp"  // IWYU pragma: keep
