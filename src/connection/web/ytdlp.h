// SPDX-License-Identifier: BSD-3-Clause

#ifndef YTDLP_H
#define YTDLP_H

#include <QString>
#include <QStringList>
#include <QUrl>
#include <functional>

/**
 * @file
 * yt-dlp, for LinkResolver (play a page link) and DownloadManager (save it),
 * each on a thread of its own. On Android it is youtubedl-android's (its own
 * Python and QuickJS) through JNI; elsewhere a yt-dlp on PATH, through
 * QProcess.
 */
namespace owl::connection::web::ytdlp {

struct Run {
  QString out;   /**< What yt-dlp wrote to stdout. */
  QString error; /**< Its words for what went wrong; empty when it worked. */
};

/** Told what is going on, for the user ("Updating yt-dlp…"). */
using StatusHandler = std::function<void(const QString& status)>;
/**
 * Each line yt-dlp writes while it runs (its progress), on a thread of the
 * library's or of run()'s caller.
 */
using LineHandler = std::function<void(const QString& line)>;

/**
 * Readies yt-dlp once per run of the app: Python is extracted the first time
 * (seconds), and yt-dlp updated from GitHub at most once a day, since YouTube
 * breaks old ones. A second thread waits for the first, so nothing runs
 * yt-dlp while it is being replaced. The error, if it can't run at all.
 */
QString prepare(const StatusHandler& status);

/**
 * Runs yt-dlp on url with options, as process_id (unique among the runs in
 * progress), until it ends or cancel(process_id) stops it, from any thread.
 * The error of a cancelled run is not meaningful.
 */
Run run(const QUrl& url, const QStringList& options, const QString& process_id,
        const LineHandler& lines = {});
void cancel(const QString& process_id);

}  // namespace owl::connection::web::ytdlp

#endif  // YTDLP_H
