// SPDX-License-Identifier: BSD-3-Clause

#ifndef MAINTHREAD_H
#define MAINTHREAD_H

#include <QObject>
#include <QString>

#include "loopbeat.h"

namespace owl::core {
class Preferences;
}

namespace owl::android::app {

/**
 * Android's main thread watched as the app's own (2026-12-23, the user:
 * "investiga se o Kotlin em si não está agarrando alguma coisa"). It isn't
 * the GUI's: Qt runs on a thread of its own, but every touch, frame and
 * service comes through Android's, and Android kills an app whose main
 * thread is stuck for 5 s. Watched while the log is on and the app is in
 * front: away from it, Qt holds what is sent there. Nothing off Android.
 */
class MainThread : public QObject {
 public:
  /** The name it goes by in the registry. */
  static constexpr const char* kName = "android";

  /** preferences must outlive this. */
  explicit MainThread(const owl::core::Preferences& preferences);

  /**
   * What Android's main thread is at right now, the innermost call first, a
   * line each; empty off Android. Any thread may ask.
   */
  static QString where();

 private:
  void update();

  const owl::core::Preferences& preferences_;
  owl::core::LoopBeat beat_;
};

}  // namespace owl::android::app

#endif  // MAINTHREAD_H
