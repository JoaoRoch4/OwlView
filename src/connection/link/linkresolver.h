// SPDX-License-Identifier: BSD-3-Clause

#ifndef LINKRESOLVER_H
#define LINKRESOLVER_H

#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUrl>
#include <atomic>

#include "linkkinds.h"

namespace owl::connection::link {

/**
 * Turns a page link (YouTube and the other sites yt-dlp knows) into one URL
 * the player opens, through yt-dlp (ytdlp.h, which readies it on first use).
 * One link at a time, on a worker thread of its own, apart from the
 * downloads'. The stream URLs expire and are tied to the address that asked,
 * so they are only kept for this run. What it learns of a site (a direct
 * file, YouTube's JS challenge needed) is kept in LinkKinds, so the next link
 * takes the fast way at once.
 */
class LinkResolver : public QObject {
  Q_OBJECT

 public:
  struct Stream {
    QUrl page;
    QUrl url; /**< What the player opens. */
    QString title;
    qint64 duration_ms = -1; /**< -1: unknown (a live stream). */
    QUrl thumbnail;
    /**
     * Whether YouTube's JS challenge was solved for it: a stream got without
     * it that the player can't open is resolved again with it.
     */
    bool challenge_solved = true;
  };

  explicit LinkResolver(QObject* parent = nullptr);
  ~LinkResolver() override;

  /**
   * Whether url is a page to resolve rather than a media file: an http(s)
   * link whose name has no media extension.
   */
  static bool isPage(const QUrl& url);
  /**
   * isPage(), less the links learnt to be direct files (LinkKinds): what the
   * player hands to resolve().
   */
  bool needsResolving(const QUrl& url) const;

  /**
   * What is known of links; the player teaches it what it finds too (a
   * "direct" link it can't open, a stream YouTube refuses).
   */
  LinkKinds& kinds() { return kinds_; }

  /**
   * What it is doing, for the user ("Resolving the link…"); empty when idle.
   */
  QString status() const { return status_; }

  /** Resolves page; a newer call cancels the one in progress. */
  void resolve(const QUrl& page);
  void cancel();

 signals:
  void statusChanged();
  void resolved(const owl::connection::link::LinkResolver::Stream& stream);
  void failed(const QUrl& page, const QString& message);

 private:
  void setStatus(const QString& status);
  void post(int generation, const QString& status);

  QThreadPool pool_; /**< One yt-dlp at a time. */
  std::atomic<int> generation_ = 0;
  QString status_;
  LinkKinds kinds_;
};

}  // namespace owl::connection::link

#endif  // LINKRESOLVER_H
