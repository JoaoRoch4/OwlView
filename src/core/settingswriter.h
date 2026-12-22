// SPDX-License-Identifier: BSD-3-Clause
#ifndef SETTINGSWRITER_H
#define SETTINGSWRITER_H

#include <owl/async/worker.h>

#include <QString>
#include <QVariant>

namespace owl::core {

/**
 * Writes the small settings (QSettings) off the GUI thread (the user,
 * 2026-12-14: "passa o TileLayout e o HomeFeed pro Worker também"):
 * QSettings syncs to the disk on the thread that set a value, and on the
 * GUI thread that is a write there. One lives in main(), made before the
 * engine and gone after it; write() queues each change on its thread, in
 * order, into a QSettings of its own. With none alive (a test, a host
 * tool), write() writes at once. Preferences keeps a writer of its own.
 */
class SettingsWriter {
 public:
  /** Becomes the writer that write() uses. */
  SettingsWriter();
  /** Writes what is queued and stops being the writer. */
  ~SettingsWriter();
  SettingsWriter(const SettingsWriter&) = delete;
  SettingsWriter& operator=(const SettingsWriter&) = delete;

  /**
   * Keeps key (with its group: `home/sort`) = value. An enum goes as an
   * int: QSettings would keep it as a serialized QVariant.
   */
  static void write(const QString& key, const QVariant& value);
  /** Until every write so far is on the disk. */
  static void flush();
  /** Whether the live writer's thread has run (for the tests). */
  [[nodiscard]] static bool threadRan();

 private:
  owl::async::Worker worker_{"settings"};
};

}  // namespace owl::core

#endif  // SETTINGSWRITER_H
