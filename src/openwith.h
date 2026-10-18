// SPDX-License-Identifier: BSD-3-Clause

#ifndef OPENWITH_H
#define OPENWITH_H

#include <qqmlregistration.h>

#include <QObject>
#include <QUrl>

// "Open with" from other apps: the files and stream links Android hands the
// app (ACTION_VIEW, through the manifest's filters), as URLs to play. A
// content:// URI that stands for a file in the shared storage (the gallery's
// MediaStore ones, the Files app's) becomes that file's path, so it has its
// name, its folder and the item menu's file actions, and plays again after a
// restart (the app has "All files access"); any other stays as it is, read
// through the grant that came with it. The start's intent is read by
// main.cpp; one that comes while the app runs reaches PlayerActivity.java,
// which passes it here.
class OpenWith : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  explicit OpenWith(QObject* parent = nullptr);
  ~OpenWith() override;

  // What the app was started to open; empty for a plain start.
  static QUrl startUrl();
  // A shared-storage content:// URI as the file's URL; else url itself.
  static QUrl resolve(const QUrl& url);

 signals:
  // A file or link handed over while the app runs.
  void opened(const QUrl& url);
};

#endif  // OPENWITH_H
