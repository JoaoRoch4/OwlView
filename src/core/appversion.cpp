// SPDX-License-Identifier: BSD-3-Clause

#include "appversion.h"

#include <QCoreApplication>
#include <QStringList>

// kAppVersion, written by cmake/appversion.cmake from VERSION.
#include "appversion_value.h"

namespace owl::core::appversion {

QString version() { return QString::fromLatin1(kAppVersion); }

int code(const QString& version) {
  // A pre-release suffix (0.1.0-beta) names the version and counts for
  // nothing: letters, digits and dots after one dash, never empty.
  const qsizetype dash = version.indexOf(QLatin1Char('-'));
  if (dash >= 0) {
    const QStringView suffix = QStringView(version).mid(dash + 1);
    if (suffix.isEmpty()) return -1;
    for (const QChar c : suffix) {
      if (!c.isLetterOrNumber() && c != QLatin1Char('.')) return -1;
    }
  }
  const QStringList parts =
      (dash >= 0 ? version.left(dash) : version).split(QLatin1Char('.'));
  if (parts.size() != 3) return -1;
  int numbers[3] = {};
  for (int i = 0; i < 3; ++i) {
    bool ok = false;
    // Digits only: toUInt() would take "+1" and spaces.
    for (const QChar c : parts.at(i)) {
      if (!c.isDigit()) return -1;
    }
    const uint number = parts.at(i).toUInt(&ok);
    if (!ok || number > (i == 0 ? 2100U : 999U)) return -1;
    numbers[i] = static_cast<int>(number);
  }
  return numbers[0] * 1000000 + numbers[1] * 1000 + numbers[2];
}

owl::presentation::ui::InfoSection section(const QString& version) {
  owl::presentation::ui::InfoSection app;
  app.title = QCoreApplication::translate("AppVersion", "App");
  app.rows.append(
      {QCoreApplication::translate("AppVersion", "Version"), version});
  return app;
}

}  // namespace owl::core::appversion
