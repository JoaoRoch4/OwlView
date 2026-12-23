// SPDX-License-Identifier: BSD-3-Clause

#include "appexit.h"

#include <QCoreApplication>
#include <QtGlobal>

#include "applogcalls.h"

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QThreadPool>
#include <bit>

#include "addresses.h"
#include "logfile.h"
#endif

namespace owl::android::app {

namespace {

#ifdef Q_OS_ANDROID

/** android/src/com/rocha/owlview/AppExit.kt. */
constexpr char kAppExit[] = OWL_JNI_CLASS("AppExit");

/**
 * Android's context, a global reference taken before quit(): endProcess()
 * runs inside ~QCoreApplication, after the platform plugin went. Never
 * freed: the process goes right after its one use.
 */
jobject g_context = nullptr;

/** restartApp() asked: the app starts again after its end. GUI thread. */
bool g_restart = false;

/**
 * A post routine, the last thing ~QCoreApplication does: every object of
 * main() is gone by now, the lists written. Without it, a process whose
 * activity was already gone (the task swiped away, the server's service
 * keeping the process) would wait for ever after main() returns: Qt's
 * exit() waits for the activity's onDestroy (androidjnimain.cpp, Qt
 * 6.12.1).
 */
void endProcess() {
  // What runs on the global pool (DownloadManager::dropWork() deleting a
  // download's work folder): ~QCoreApplication would wait for it, but only
  // after the post routines (qcoreapplication.cpp, Qt 6.12.1).
  QThreadPool::globalInstance()->waitForDone();
  // The log's last lines: its writer would write them in a static
  // destructor, which a killed process never runs.
  owl::core::logfile::flush();
  QJniObject::callStaticMethod<void>(
      kAppExit, g_restart ? "restartProcess" : "endProcess",
      "(Landroid/content/Context;)V", g_context);
}

/** AppExit.kt's quitApp(), on Android's main thread: posted to Qt's. */
void onQuitApp(JNIEnv*, jclass) {
  QMetaObject::invokeMethod(qApp, [] { closeApp(); }, Qt::QueuedConnection);
}

#endif

}  // namespace

void closeApp() {
#ifdef Q_OS_ANDROID
  // Once, however many times it is asked: one post routine.
  [[maybe_unused]] static const bool armed = [] {
    QJniEnvironment env;
    g_context = env->NewGlobalRef(
        QNativeInterface::QAndroidApplication::context().object());
    qAddPostRoutine(endProcess);
    return true;
  }();
#endif
  owl::core::applog::info(owl::core::applog::kAndroid, "app: closing");
  QCoreApplication::quit();
}

void restartApp() {
#ifdef Q_OS_ANDROID
  g_restart = true;
#endif
  closeApp();
}

void registerAppExit() {
#ifdef Q_OS_ANDROID
  static const bool registered = [] {
    QJniEnvironment env;
    // JNI's void*.
    auto* const quit = std::bit_cast<void*>(&onQuitApp);
    return env.registerNativeMethods(kAppExit, {{"quitApp", "()V", quit}});
  }();
  if (!registered) {
    owl::core::applog::warning(owl::core::applog::kAndroid,
                               "app: AppExit.quitApp() not registered: Close "
                               "ends the process without saving");
  }
#endif
}

}  // namespace owl::android::app
