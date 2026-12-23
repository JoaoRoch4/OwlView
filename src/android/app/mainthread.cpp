// SPDX-License-Identifier: BSD-3-Clause

#include "mainthread.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QLatin1StringView>
#include <functional>
#include <utility>

#include "preferences.h"

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>

#include "addresses.h"
#endif

namespace owl::android::app {

namespace {

void toAndroid(std::function<void()> call) {
#ifdef Q_OS_ANDROID
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread(
      std::move(call));
#else
  static_cast<void>(call);
#endif
}

}  // namespace

MainThread::MainThread(const owl::core::Preferences& preferences)
    : preferences_(preferences), beat_(kName, &toAndroid) {
#ifdef Q_OS_ANDROID
  connect(&preferences, &owl::core::Preferences::logLevelChanged, this,
          &MainThread::update);
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          &MainThread::update);
  update();
#endif
}

void MainThread::update() {
  beat_.setOn(QGuiApplication::applicationState() == Qt::ApplicationActive &&
              preferences_.logLevel() != QLatin1StringView("off"));
}

QString MainThread::where() {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  const QString at =
      QJniObject::callStaticObjectMethod(OWL_JNI_CLASS("MainThread"), "where",
                                         "()Ljava/lang/String;")
          .toString();
  env.checkAndClearExceptions();
  return at;
#else
  return {};
#endif
}

}  // namespace owl::android::app
