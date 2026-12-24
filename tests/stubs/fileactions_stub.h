// SPDX-License-Identifier: BSD-3-Clause

#ifndef FILEACTIONS_STUB_H
#define FILEACTIONS_STUB_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include "inforows.h"
// Whole: moc registers the MediaList* its invokables take.
#include "medialist.h"

namespace owl::storage {

// The screen tests' FileActions and FileAction (src/fileactions.h): the item
// menu's QML API with nothing behind it (the real one renames, trashes and
// downloads through Android). It keeps what the menu ran, for the tests.
struct FileAction {
  Q_GADGET
  QML_VALUE_TYPE(fileAction)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString key MEMBER key FINAL)
  Q_PROPERTY(QString text MEMBER text FINAL)
  Q_PROPERTY(QString icon MEMBER icon FINAL)
  Q_PROPERTY(QString ask MEMBER ask FINAL)
  Q_PROPERTY(QString question MEMBER question FINAL)
  Q_PROPERTY(bool danger MEMBER danger FINAL)

 public:
  QString key;
  QString text;
  QString icon;
  QString ask;
  QString question;
  bool danger = false;

  friend bool operator==(const FileAction&, const FileAction&) = default;
};

class FileActions : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(bool canPaste READ canPaste NOTIFY clipboardChanged FINAL)
  Q_PROPERTY(
      QString clipboardText READ clipboardText NOTIFY clipboardChanged FINAL)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)

 public:
  using QObject::QObject;

  bool canPaste() const { return false; }
  QString clipboardText() const { return {}; }
  bool busy() const { return false; }

  Q_INVOKABLE void paste(const QUrl& /*folder*/) {}
  // "Info" alone: enough for the menu to open.
  Q_INVOKABLE QList<owl::storage::FileAction> actionsFor(
      const QUrl& url, int list_row = -1,
      owl::library::MediaList* list = nullptr) const;
  Q_INVOKABLE qint64 durationOf(const QUrl& /*url*/) const { return -1; }
  Q_INVOKABLE QString fileName(const QUrl& url) const;
  Q_INVOKABLE void run(const QString& key, const QUrl& url, int list_row = -1,
                       const QString& name = QString(),
                       owl::library::MediaList* list = nullptr);

  // The bar's buttons and its menu's rows, as the real one words them.
  Q_INVOKABLE QList<owl::storage::FileAction> actionsForMany(
      const QList<QUrl>& sources) const;
  Q_INVOKABLE void runMany(const QString& key, const QList<QUrl>& sources);

  // "<key> <url>" of each run(), and "<key> <url> <url>…" of each runMany(),
  // oldest first.
  QStringList ran;

 signals:
  void clipboardChanged();
  void busyChanged();
  void failed(const QString& message);
  void reduceRequested(const QUrl& url);
  void addToRequested(const QUrl& url);
  void addManyToRequested(const QList<QUrl>& sources);
  void tagSearchRequested(const QString& text);
  void moved(const QUrl& from, const QUrl& to);
  void removed(const QUrl& url);
};

}  // namespace owl::storage

#endif  // FILEACTIONS_STUB_H
