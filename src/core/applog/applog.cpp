// SPDX-License-Identifier: BSD-3-Clause
#include "applog.h"

#include <owl/log/level.h>

#include <array>
#include <optional>
#include <string>

#include "logfile.h"

namespace owl::core::applog {

namespace {

/** Before a fatal message ends the app: every line on disk first. */
void flushBeforeFatal() { AppLog::instance().flush(); }

/** At the program's end: the log's thread delivers the rest, for good. */
struct Closer {
  Closer() = default;
  Closer(const Closer&) = delete;
  Closer& operator=(const Closer&) = delete;
  ~Closer() { AppLog::instance().close(); }
};

}  // namespace

AppLog& AppLog::instance() {
  // Made on first use and never destroyed: lines logged while static
  // objects are torn down still find it.
  static AppLog* const log = new AppLog();  // NOLINT: lives to the end
  static const Closer closer;
  return *log;
}

AppLog::AppLog()
    : logger_(owl::log::kBuild),
      ring_(kRingLines),
      fanout_(std::array<qlog::Sink, 2>{
          qlog::Sink::of<&owl::core::logfile::write>(), ring_.sink()}),
      thread_(fanout_.sink()),
      bridge_(logger_, HDelegate<void()>::of<&flushBeforeFatal>()) {
  logger_.set_sink(thread_.sink());
}

bool AppLog::setLevelName(const QString& name) {
  // Off: no line is formatted nor kept, and the log's thread ends (the user,
  // 2026-12-14: "Nao tem opção pra desligar o log que consome processador").
  if (name == QLatin1StringView(kOff)) {
    setEnabled(false);
    return true;
  }
  const std::optional<owl::log::Level> level =
      owl::log::level_from(name.toStdString());
  if (!level) return false;
  logger_.set_level(*level);
  setEnabled(true);
  return true;
}

void AppLog::setEnabled(bool on) {
  logger_.set_enabled(on);
  if (!on) thread_.stop();
}

QString AppLog::levelName() const {
  if (!logger_.enabled()) return QString::fromLatin1(kOff);
  const std::string_view name = owl::log::name_of(logger_.level());
  return QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size()));
}

}  // namespace owl::core::applog
