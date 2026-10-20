// SPDX-License-Identifier: BSD-3-Clause

#ifndef OPENWITH_H
#define OPENWITH_H

#include <qqmlregistration.h>

#include <QObject>
#include <QUrl>

// "Open with" from other apps: the files and stream links Android hands the
// app (ACTION_VIEW, through the manifest's filters), as URLs to play, and the
// links shared to it (ACTION_SEND, the share sheet's "Download video" and
// "Play video"). A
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

  // What the app was started to open (a file, or a link shared to "Play
  // video"); empty for a plain start.
  static QUrl startUrl();
  // The link the app was started to download ("Download video"); empty
  // otherwise.
  Q_INVOKABLE static QString startDownload();
  // The first http(s) link in text (a share often puts a title first);
  // empty if none.
  static QString linkIn(const QString& text);
  // After "Download video": a short message, and the app the link came from
  // back on screen.
  Q_INVOKABLE static void returnToSender(const QString& message);
  // A shared-storage content:// URI as the file's URL; else url itself.
  static QUrl resolve(const QUrl& url);

 signals:
  // A file or link handed over while the app runs.
  void opened(const QUrl& url);
  // A link shared to "Download video" while the app runs; empty if the
  // shared text held none.
  void downloadRequested(const QString& link);
};

#endif  // OPENWITH_H
