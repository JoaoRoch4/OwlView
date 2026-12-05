// SPDX-License-Identifier: BSD-3-Clause

#ifndef IMAGEFETCH_H
#define IMAGEFETCH_H

#include <QByteArray>
#include <QImage>
#include <QUrl>

/**
 * @file
 * Pictures from the web: a link's thumbnail (yt-dlp names it), downloaded
 * with libcurl (vcpkg, over mbedTLS, with the system's certificates) and
 * decoded with libwebp when it is WebP (YouTube's are), else by Qt. Blocks:
 * for worker threads (Thumbnailer's).
 */
namespace owl::connection::web::imagefetch {

/**
 * The body of an http(s) GET, redirects followed; empty when it fails or
 * passes max_bytes.
 */
QByteArray get(const QUrl& url, qint64 max_bytes = 20 << 20);
/** A WebP picture (its first frame), or a null QImage. */
QImage decodeWebp(const QByteArray& data);
/** get() and decode; a null QImage when either fails. */
QImage fetch(const QUrl& url);

}  // namespace owl::connection::web::imagefetch

#endif  // IMAGEFETCH_H
