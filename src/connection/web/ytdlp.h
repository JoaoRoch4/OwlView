// SPDX-License-Identifier: BSD-3-Clause

#ifndef YTDLP_H
#define YTDLP_H

#include <QString>
#include <QStringList>
#include <QUrl>
#include <functional>

class QSettings;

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

/** Told what is going on, for the user ("Preparing yt-dlp…"). */
using StatusHandler = std::function<void(const QString& status)>;
/**
 * Each line yt-dlp writes while it runs (its progress), on a thread of the
 * library's or of run()'s caller.
 */
using LineHandler = std::function<void(const QString& line)>;

/**
 * Readies yt-dlp once per run of the app: Python and yt-dlp are extracted the
 * first time (seconds). The yt-dlp is the APK's (`res/raw/ytdlp`: GitHub's,
 * built with the APK by `cmake/ytdlp_zipapp.py` since 0.0.79), never updated
 * at run time (the user, 2026-12-12: "desliga essa função"); a new build of
 * the app replaces the copy extracted before (dropStaleBundle()). A second
 * thread waits for the first. The error, if it can't run at all.
 */
QString prepare(const StatusHandler& status);

/**
 * Drops the yt-dlp youtubedl-android extracted (unpacked) when the app's
 * build changed since: the library copies the APK's yt-dlp only when that
 * file is missing, so a new build would keep running the old one. settings
 * keeps the build it last saw. True when it dropped the file.
 */
bool dropStaleBundle(const QString& unpacked, const QString& build,
                     QSettings& settings);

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
