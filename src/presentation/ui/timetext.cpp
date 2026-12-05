// SPDX-License-Identifier: BSD-3-Clause

#include "timetext.h"

#include <QLatin1Char>
#include <algorithm>

namespace owl::presentation::ui {

namespace {

QString twoDigits(qint64 n) {
  return QStringLiteral("%1").arg(n, 2, 10, QLatin1Char('0'));
}

}  // namespace

QString clockText(qint64 ms) {
  const qint64 seconds = std::max<qint64>(ms, 0) / 1000;
  const QString rest =
      twoDigits(seconds / 60 % 60) + QLatin1Char(':') + twoDigits(seconds % 60);
  return seconds >= 3600
             ? QString::number(seconds / 3600) + QLatin1Char(':') + rest
             : rest;
}

QString longClockText(qint64 ms) {
  const qint64 seconds = std::max<qint64>(ms, 0) / 1000;
  return twoDigits(seconds / 3600) + QLatin1Char(':') +
         twoDigits(seconds / 60 % 60) + QLatin1Char(':') +
         twoDigits(seconds % 60);
}

QString TimeText::clock(double ms) {
  return clockText(static_cast<qint64>(ms));
}

QString TimeText::longClock(double ms) {
  return longClockText(static_cast<qint64>(ms));
}

}  // namespace owl::presentation::ui

#include "moc_timetext.cpp"  // IWYU pragma: keep
