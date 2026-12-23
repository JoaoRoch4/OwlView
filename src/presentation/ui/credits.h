// SPDX-License-Identifier: BSD-3-Clause

#ifndef CREDITS_H
#define CREDITS_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>

namespace owl::presentation::ui {

/** One credit: a line, the page it opens, and the licence's own text. */
struct Credit {
  Q_GADGET
  QML_VALUE_TYPE(credit)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString text MEMBER text FINAL)
  Q_PROPERTY(QString url MEMBER url FINAL)
  /** Empty when the licence asks for none. */
  Q_PROPERTY(QString notice MEMBER notice FINAL)

 public:
  QString text;
  QString url;
  QString notice;

  friend bool operator==(const Credit&, const Credit&) = default;
};

/**
 * Settings → Credits: where the icons come from (the user, 2026-12-23: the
 * line of SVG Repo in the app, with the creators' credits and the licences).
 * Never translated: the names and the licences are their owners' own words.
 */
class Credits : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(
      QList<owl::presentation::ui::Credit> icons READ icons CONSTANT FINAL)

 public:
  using QObject::QObject;

  static QList<Credit> icons();
};

}  // namespace owl::presentation::ui

#endif  // CREDITS_H
