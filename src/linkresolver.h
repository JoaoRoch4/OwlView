// SPDX-License-Identifier: BSD-3-Clause

#ifndef LINKRESOLVER_H
#define LINKRESOLVER_H

#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUrl>
#include <atomic>

// Turns a page link (YouTube and the other sites yt-dlp knows) into one URL
// the player opens, through yt-dlp (ytdlp.h, which readies it on first use).
// One link at a time, on a worker thread of its own, apart from the
// downloads'. The stream URLs expire and are tied to the address that asked,
// so they are only kept for this run.
class LinkResolver : public QObject {
  Q_OBJECT

 public:
  struct Stream {
    QUrl page;
    QUrl url;  // What the player opens.
    QString title;
    qint64 duration_ms = -1;  // -1: unknown (a live stream).
    QUrl thumbnail;
  };

  explicit LinkResolver(QObject* parent = nullptr);
  ~LinkResolver() override;

  // Whether url is a page to resolve rather than a media file: an http(s)
  // link whose name has no media extension.
  static bool isPage(const QUrl& url);

  // What it is doing, for the user ("Resolving the link…"); empty when idle.
  QString status() const { return status_; }

  // Resolves page; a newer call cancels the one in progress.
  void resolve(const QUrl& page);
  void cancel();

 signals:
  void statusChanged();
  void resolved(const LinkResolver::Stream& stream);
  void failed(const QUrl& page, const QString& message);

 private:
  void setStatus(const QString& status);
  void post(int generation, const QString& status);

  QThreadPool pool_;  // One yt-dlp at a time.
  std::atomic<int> generation_ = 0;
  QString status_;
};

#endif  // LINKRESOLVER_H
