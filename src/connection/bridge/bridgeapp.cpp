// SPDX-License-Identifier: BSD-3-Clause

#include "bridgeapp.h"

#include <QDateTime>
#include <algorithm>
#include <array>

#include "applogcalls.h"
#include "preferences.h"

namespace owl::connection::bridge {

void BridgeApp::scriptLog(double time, const QString& level,
                          const QString& text) const {
  // Not received while Settings' switch is off (Preferences::scriptLog).
  if (const owl::core::Preferences* prefs = owl::core::Preferences::instance();
      prefs && !prefs->scriptLog())
    return;
  namespace applog = owl::core::applog;
  const QString when = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(time))
                           .toLocalTime()
                           .toString(QStringLiteral("HH:mm:ss"));
  // The protocol let through only these four.
  struct Write {
    QLatin1StringView level;
    void (*write)(const QString&, const QString&);
  };
  static constexpr auto kWrites = std::to_array<Write>({
      {QLatin1StringView("debug"),
       [](const QString& at, const QString& words) {
         applog::debug(applog::kIbhScript, "{} {}", at, words);
       }},
      {QLatin1StringView("info"),
       [](const QString& at, const QString& words) {
         applog::info(applog::kIbhScript, "{} {}", at, words);
       }},
      {QLatin1StringView("warn"),
       [](const QString& at, const QString& words) {
         applog::warning(applog::kIbhScript, "{} {}", at, words);
       }},
      {QLatin1StringView("error"),
       [](const QString& at, const QString& words) {
         applog::error(applog::kIbhScript, "{} {}", at, words);
       }},
  });
  const auto found = std::ranges::find_if(
      kWrites, [&level](const Write& row) { return level == row.level; });
  if (found != kWrites.end()) found->write(when, text);
}

}  // namespace owl::connection::bridge

#include "moc_bridgeapp.cpp"  // IWYU pragma: keep
