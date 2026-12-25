// SPDX-License-Identifier: BSD-3-Clause

#ifndef CREDITS_H
#define CREDITS_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>

namespace owl::presentation::ui {

/** One credit: a line, the page it opens, and its licence. */
struct Credit {
  Q_GADGET
  QML_VALUE_TYPE(credit)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString text MEMBER text FINAL)
  /** Empty: the line opens nothing. */
  Q_PROPERTY(QString url MEMBER url FINAL)
  /** What Credits::notice() reads; empty without a text of its own. */
  Q_PROPERTY(QString licence MEMBER licence FINAL)

 public:
  QString text;
  QString url;
  QString licence;

  friend bool operator==(const Credit&, const Credit&) = default;
};

/** A library built into the app, as vcpkg describes it. */
struct Library {
  QString name;
  QString version;
  QString licence; /**< Its SPDX name; empty when vcpkg has none. */
  QString url;     /**< Its GitHub repository, else its own page. */

  friend bool operator==(const Library&, const Library&) = default;
};

/** The lines of :/credits/libraries.tsv (cmake/credits.cmake). */
QList<Library> librariesOf(const QString& table);

/**
 * Settings → Credits: everyone whose work is in the app (the user,
 * 2026-12-23: "creditos pra todo mundo"): the icons, the pictures, the
 * sounds, the programs inside the APK, and each library with its GitHub page
 * and its authors' own notice. Never translated: the names and the licences are
 * their owners' own words.
 */
class Credits : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(QList<owl::presentation::ui::Credit> app READ app CONSTANT FINAL)
  Q_PROPERTY(
      QList<owl::presentation::ui::Credit> icons READ icons CONSTANT FINAL)
  Q_PROPERTY(QList<owl::presentation::ui::Credit> pictures READ pictures
                 CONSTANT FINAL)
  Q_PROPERTY(
      QList<owl::presentation::ui::Credit> sounds READ sounds CONSTANT FINAL)
  Q_PROPERTY(QList<owl::presentation::ui::Credit> programs READ programs
                 CONSTANT FINAL)
  Q_PROPERTY(QList<owl::presentation::ui::Credit> libraries READ libraries
                 CONSTANT FINAL)
  Q_PROPERTY(
      QList<owl::presentation::ui::Credit> owners READ owners CONSTANT FINAL)

 public:
  using QObject::QObject;

  /** The app itself, and what it started from. */
  static QList<Credit> app();
  static QList<Credit> icons();
  static QList<Credit> pictures();
  static QList<Credit> sounds();
  /** Qt, and what the APK carries beside the libraries. */
  static QList<Credit> programs();
  static QList<Credit> libraries();
  /**
   * The tools, languages and formats the app is made with, by whose they are
   * (the user, 2026-12-23: "Android, gtest, adress sanitizer é propriedade
   * da google. Github, vcpkg, vscode, wmv, typescript, webp da
   * Microsoft…"; WebP is Google's).
   */
  static QList<Credit> owners();
  /** The libraries as vcpkg names them, for the technical info. */
  static QList<Library> built();

  /** A licence's whole text, read when it is asked for. */
  Q_INVOKABLE static QString notice(const QString& licence);
};

}  // namespace owl::presentation::ui

#endif  // CREDITS_H
