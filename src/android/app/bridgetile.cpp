// SPDX-License-Identifier: BSD-3-Clause

#include "bridgetile.h"

#include <QCoreApplication>
#include <QMetaObject>
#include <QPointer>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <bit>

#include "addresses.h"
#include "applogcalls.h"
#endif

namespace owl::android::app {

namespace {

/** The one instance, for Android's taps. The main thread's alone. */
QPointer<BridgeTile> instance;

#ifdef Q_OS_ANDROID

/** android/src/com/rocha/owlview/BridgeTile.kt. */
constexpr char kTile[] = OWL_JNI_CLASS("BridgeTile");

/** BridgeTile.kt's switchServer(), on Android's main thread. */
void onSwitchServer(JNIEnv* /*env*/, jclass, jboolean on) {
  BridgeTile::tap(on != JNI_FALSE);
}

#endif

}  // namespace

BridgeTile::BridgeTile(QObject* parent) : QObject(parent) {
  instance = this;
#ifdef Q_OS_ANDROID
  static const bool registered = [] {
    QJniEnvironment env;
    // JNI's void*.
    auto* const tapped = std::bit_cast<void*>(&onSwitchServer);
    return env.registerNativeMethods(kTile, {{"switchServer", "(Z)V", tapped}});
  }();
  if (!registered) {
    owl::core::applog::warning(owl::core::applog::kAndroid,
                               "tile: BridgeTile.switchServer() not "
                               "registered: a tap opens the app");
  }
#endif
}

BridgeTile::~BridgeTile() = default;

void BridgeTile::show([[maybe_unused]] bool listening) {
#ifdef Q_OS_ANDROID
  QJniObject::callStaticMethod<void>(kTile, "show", "(Z)V",
                                     static_cast<jboolean>(listening));
#endif
}

bool BridgeTile::takeOpened() {
#ifdef Q_OS_ANDROID
  return QJniObject::callStaticMethod<jboolean>(kTile, "takeOpened", "()Z") !=
         JNI_FALSE;
#else
  return false;
#endif
}

void BridgeTile::leave() {
#ifdef Q_OS_ANDROID
  QJniObject::callStaticMethod<void>(
      kTile, "leave", "(Landroid/app/Activity;)V",
      QNativeInterface::QAndroidApplication::context().object());
#endif
}

void BridgeTile::tap(bool on) {
  QMetaObject::invokeMethod(
      qApp,
      [on] {
        if (instance) emit instance->asked(on);
      },
      Qt::QueuedConnection);
}

}  // namespace owl::android::app

#include "moc_bridgetile.cpp"  // IWYU pragma: keep
