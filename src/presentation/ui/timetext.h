// SPDX-License-Identifier: BSD-3-Clause

#ifndef TIMETEXT_H
#define TIMETEXT_H

#include <qqmlregistration.h>

#include <QObject>
#include <QString>

namespace owl::presentation::ui {

/**
 * A length or a position as the app words it: "03:59", "1:02:03" (minutes
 * and seconds two digits, the hours only past an hour). Negative reads as 0.
 * One place for what C++ and QML wrote seven times (one of them, by QTime,
 * went back to 0:00 past 24 hours).
 */
QString clockText(qint64 ms);
/** "00:03:59": always the hours (the seek bar's times). */
QString longClockText(qint64 ms);

/** The same for QML: TimeText.clock(duration). */
class TimeText : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  /** QML's numbers are doubles; whole milliseconds are kept. */
  Q_INVOKABLE static QString clock(double ms);
  Q_INVOKABLE static QString longClock(double ms);
};

}  // namespace owl::presentation::ui

#endif  // TIMETEXT_H
