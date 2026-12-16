// SPDX-License-Identifier: BSD-3-Clause

#ifndef GALLERYDL_H
#define GALLERYDL_H

#include <QString>
#include <QStringList>
#include <QUrl>

namespace owl::connection::gallery {

/**
 * What a board knows of the user (BoardLogins): rule34's API key and user
 * id, the login's Cookie header (cf_clearance included) and the browser's
 * User-Agent the cookie belongs to.
 */
struct BoardLogin {
  QString apiKey;
  QString userId;
  QString cookie;
  QString userAgent;
  bool isEmpty() const {
    return apiKey.isEmpty() && cookie.isEmpty() && userAgent.isEmpty();
  }
};

// gallery-dl in a process of its own, one per download (the user's choice,
// 2026-11-25): on Android youtubedl-android's Python running the app's
// gallery-dl zip, elsewhere a gallery-dl on PATH (or MEDIAPLAYER_GALLERYDL).
// From a worker thread only.
namespace gallerydl {

struct Run {
  QStringList files; /**< What it downloaded into dir. */
  QString metadata;  /**< The .json beside the first file; empty if none. */
  QString error;     /**< Empty when it worked. */
  /** gallery-dl's last words, for the log: forLog() of its output. */
  QString output;
};

/**
 * The last lines of gallery-dl's output, for the log, with every secret of
 * a login hidden (an `api_key`, a `user_id`, a `pass_hash`, a cookie).
 */
QString forLog(const QString& output);

/**
 * Downloads post into dir with its metadata (-o tags=false: the API, never
 * the post's page; --write-metadata), or only the metadata (metadataOnly),
 * as process_id
 * until it ends or cancel(process_id). login's secrets go in files inside
 * dir (600), gone when the run ends, never on the command line.
 */
Run run(const QUrl& post, const QString& dir, bool metadataOnly,
        const QString& processId, const BoardLogin& login = {});
void cancel(const QString& processId);

}  // namespace gallerydl

}  // namespace owl::connection::gallery

#endif  // GALLERYDL_H
