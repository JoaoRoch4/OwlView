// SPDX-License-Identifier: BSD-3-Clause

#include "settingswriter.h"

#include <QSettings>
#include <atomic>
#include <utility>

namespace owl::core {

namespace {

/** The live writer; set and cleared on the GUI thread, read there. */
std::atomic<SettingsWriter*> g_writer{nullptr};

void writeNow(const QString& key, const QVariant& value) {
  QSettings settings;
  settings.setValue(key, value);
  settings.sync();
}

}  // namespace

SettingsWriter::SettingsWriter() { g_writer = this; }

SettingsWriter::~SettingsWriter() {
  if (g_writer == this) g_writer = nullptr;
  worker_.close();  // What is queued is written before this returns.
}

void SettingsWriter::write(const QString& key, const QVariant& value) {
  SettingsWriter* writer = g_writer;
  if (writer == nullptr) {
    writeNow(key, value);
    return;
  }
  // Copies, not the const references: a task moves what it holds.
  writer->worker_.post(
      [key = QString(key), value = QVariant(value)] { writeNow(key, value); });
}

void SettingsWriter::flush() {
  if (SettingsWriter* writer = g_writer) writer->worker_.flush();
}

bool SettingsWriter::threadRan() {
  SettingsWriter* writer = g_writer;
  return writer != nullptr && writer->worker_.running();
}

}  // namespace owl::core
