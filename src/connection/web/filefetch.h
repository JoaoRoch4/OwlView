// SPDX-License-Identifier: BSD-3-Clause

#ifndef FILEFETCH_H
#define FILEFETCH_H

#include <QString>
#include <QUrl>
#include <QtTypes>
#include <functional>

/**
 * @file
 * A file from the web into a part file, with libcurl (vcpkg, over mbedTLS,
 * with the system's certificates): the Downloads tab's pictures, which need
 * no yt-dlp. A part file already there is resumed with an HTTP Range, so a
 * download paused (or cut by closing the app) goes on from where it stopped.
 */
namespace owl::connection::web::filefetch {

struct Progress {
  qint64 received = 0; /**< In the part file, resumed bytes included. */
  qint64 total = -1;   /**< -1 while unknown. */
  double bytes_per_second = 0;
};

/** Called on the fetching thread now and then; false stops the transfer. */
using ProgressHandler = std::function<bool(const Progress&)>;

struct Result {
  QString error;        /**< Empty when it worked or was stopped. */
  bool stopped = false; /**< The handler said stop; the part file stays. */
};

/**
 * Downloads url into part_path, appending to what it holds (an HTTP Range);
 * a server that sends the whole file again starts the part over. Redirects
 * followed, referer sent when valid. Blocks: for worker threads.
 */
Result fetch(const QUrl& url, const QString& part_path, const QUrl& referer,
             const ProgressHandler& progress);

}  // namespace owl::connection::web::filefetch

#endif  // FILEFETCH_H
