// SPDX-License-Identifier: BSD-3-Clause

#include "filefetch.h"

#include <curl/curl.h>
#include <owl/async/registry.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QIODevice>
#include <cstddef>
#include <utility>

#include "curlcerts.h"

namespace owl::connection::web::filefetch {
namespace {

QString translate(const char* text) {
  return QCoreApplication::translate("filefetch", text);
}

/** One request's state, for libcurl's callbacks. */
struct Transfer {
  QFile* file = nullptr;
  qint64 offset = 0; /**< What the part held when the request began. */
  const ProgressHandler* progress = nullptr;
  curl_off_t seen = 0; /**< The bytes at the last report. */
  CURL* curl = nullptr;
  bool write_failed = false;
};

size_t write(char* data, size_t size, size_t count, void* user) {
  auto* transfer = static_cast<Transfer*>(user);
  const qint64 length = static_cast<qint64>(size) * static_cast<qint64>(count);
  if (transfer->file->write(data, length) != length) {
    transfer->write_failed = true;
    return 0;  // libcurl stops with CURLE_WRITE_ERROR.
  }
  return size * count;
}

/**
 * Every time libcurl reports (the caller decides how often to show it);
 * non-zero stops the transfer (CURLE_ABORTED_BY_CALLBACK).
 */
int report(void* user, curl_off_t total, curl_off_t now,
           curl_off_t /*upload_total*/, curl_off_t /*upload_now*/) {
  auto* transfer = static_cast<Transfer*>(user);
  // More came: the download goes on, however long it takes.
  if (std::exchange(transfer->seen, now) != now) owl::async::heartbeat();
  if (!*transfer->progress) return 0;
  curl_off_t speed = 0;
  curl_easy_getinfo(transfer->curl, CURLINFO_SPEED_DOWNLOAD_T, &speed);
  const Progress progress{
      .received = transfer->offset + now,
      // libcurl says 0 while it doesn't know (no Content-Length).
      .total = total > 0 ? transfer->offset + total : -1,
      .bytes_per_second = static_cast<double>(speed)};
  return (*transfer->progress)(progress) ? 0 : 1;
}

bool isWebLink(const QUrl& link) {
  return link.isValid() && (link.scheme() == QLatin1String("http") ||
                            link.scheme() == QLatin1String("https"));
}

}  // namespace

Result fetch(const QUrl& url, const QString& part_path, const QUrl& referer,
             const ProgressHandler& progress) {
  Result result;
  if (!isWebLink(url)) {
    result.error = translate("Not a web link.");
    return result;
  }
  curlcerts::init();
  // ReadWrite keeps what is there (Append would refuse to start over).
  QFile file(part_path);
  if (!file.open(QIODevice::ReadWrite)) {
    result.error = translate("Can't write %1.").arg(part_path);
    return result;
  }
  const QByteArray address = url.toEncoded();
  const QByteArray site =
      isWebLink(referer) ? referer.toEncoded() : QByteArray();
  // A second time only to start over, when the server ignored the Range.
  for (int attempt = 0; attempt < 2; ++attempt) {
    const qint64 offset = file.size();
    file.seek(offset);
    CURL* curl = curl_easy_init();
    if (!curl) {
      result.error = translate("libcurl didn't start.");
      break;
    }
    Transfer transfer{
        .file = &file, .offset = offset, .progress = &progress, .curl = curl};
    curl_easy_setopt(curl, CURLOPT_URL, address.constData());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    // A stalled connection ends (under 1 byte/s for a minute) instead of
    // holding one of the download slots for good.
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 60L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);  // Worker threads.
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "MediaPlayer (libcurl)");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, report);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    if (!site.isEmpty()) {
      curl_easy_setopt(curl, CURLOPT_REFERER, site.constData());
    }
    if (offset > 0) {
      curl_easy_setopt(curl, CURLOPT_RESUME_FROM_LARGE,
                       static_cast<curl_off_t>(offset));
    }
    curlcerts::use(curl);
    const CURLcode code = curl_easy_perform(curl);
    long status = 0;  // NOLINT(google-runtime-int): libcurl's type.
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(curl);
    // A 200 with the whole file to a Range: libcurl refuses to append it.
    if (code == CURLE_RANGE_ERROR && offset > 0) {
      file.resize(0);
      continue;
    }
    if (code == CURLE_ABORTED_BY_CALLBACK) {
      result.stopped = true;
    } else if (transfer.write_failed) {
      result.error = translate("Can't write %1.").arg(part_path);
    } else if (code == CURLE_HTTP_RETURNED_ERROR) {
      result.error = translate("The server answered %1.").arg(status);
    } else if (code != CURLE_OK) {
      result.error = QString::fromUtf8(curl_easy_strerror(code));
    }
    break;
  }
  file.close();
  return result;
}

}  // namespace owl::connection::web::filefetch
