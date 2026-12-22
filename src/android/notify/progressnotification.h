// SPDX-License-Identifier: BSD-3-Clause

#ifndef PROGRESSNOTIFICATION_H
#define PROGRESSNOTIFICATION_H

#include <QString>
#include <string_view>

#include "latestcall.h"

namespace owl::android::notify {

/**
 * A foreground service of the app's with its progress notification
 * (DownloadService.kt, ReduceService.kt): it keeps the app alive while the
 * work lasts. Used on the GUI thread, which never waits for Android
 * (LatestCall). Elsewhere it does nothing.
 */
class ProgressNotification {
 public:
  /** java_class has start(), update() and stop() (OWL_JNI_CLASS); a literal.
   * thread names the thread its calls run on. */
  ProgressNotification(const char* java_class, std::string_view thread)
      : java_class_(java_class), calls_(thread) {}

  /** Starts the service if it isn't on; percent < 0: no end known. */
  void show(const QString& title, const QString& text, int percent);
  /** Stops the service, if it is on. */
  void hide();

 private:
  const char* const java_class_;
  bool shown_ = false; /**< GUI thread. */
  bool on_ = false;    /**< calls_'s thread: the service was started. */
  LatestCall calls_;   /**< Last: its call touches on_. */
};

}  // namespace owl::android::notify

#endif  // PROGRESSNOTIFICATION_H
