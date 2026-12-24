// SPDX-License-Identifier: BSD-3-Clause

#ifndef LINKRESOLVER_H
#define LINKRESOLVER_H

#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUrl>
#include <atomic>
#include <memory>

#include "linkanswer.h"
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
    QUrl url;   /**< What the player opens. */
    QUrl audio; /**< Its sound, when that is a file apart (StreamPair). */
    QString title;
    qint64 duration_ms = -1; /**< -1: unknown (a live stream). */
    QUrl thumbnail;
    QString artist;
    /**
     * Whether YouTube's JS challenge was solved for it: a stream got without
     * it that the player can't open is resolved again with it.
     */
    bool challenge_solved = true;
  };

  explicit LinkResolver(QObject* parent = nullptr);
  /** One that shares what another learnt (its kinds(), which outlive it). */
  explicit LinkResolver(LinkKinds& kinds, QObject* parent = nullptr);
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

  /**
   * Resolves page; a newer call cancels the one in progress. A list's page
   * (isListPage()) answers with listed(), any other with resolved(). apart:
   * the picture and the sound may come as two files, as YouTube gives HD.
   */
  void resolve(const QUrl& page, bool apart = true);
  void cancel();

 signals:
  void statusChanged();
  void resolved(const owl::connection::link::LinkResolver::Stream& stream);
  void listed(const QUrl& page, const owl::connection::link::LinkList& list);
  void failed(const QUrl& page, const QString& message);

 private:
  /** yt-dlp's process for the resolve numbered generation, to cancel it. */
  QString processId(int generation) const;
  void setStatus(const QString& status);
  void post(int generation, const QString& status);

  QThreadPool pool_; /**< One yt-dlp at a time. */
  const int number_; /**< Among the resolvers. */
  std::atomic<int> generation_ = 0;
  QString status_;
  std::unique_ptr<LinkKinds> own_kinds_; /**< None: another's. */
  LinkKinds& kinds_;
};

}  // namespace owl::connection::link

#endif  // LINKRESOLVER_H
