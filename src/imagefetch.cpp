// SPDX-License-Identifier: BSD-3-Clause

#include "imagefetch.h"

#include <curl/curl.h>
#include <webp/decode.h>

#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace imagefetch {
namespace {

// What curl writes, up to a limit.
struct Body {
  QByteArray bytes;
  qint64 limit = 0;
};

size_t append(char* data, size_t size, size_t count, void* user) {
  auto* body = static_cast<Body*>(user);
  const size_t length = size * count;
  if (body->bytes.size() + static_cast<qint64>(length) > body->limit) {
    return 0;  // Stop.
  }
  body->bytes.append(data, static_cast<qsizetype>(length));
  return length;
}

// The system's certificate authorities: Android's (in the Conscrypt APEX
// since Android 14, kept up to date by Google Play, else the system's
// folder), or a Linux bundle (Termux's, Fedora's, Debian's).
void useCertificates(CURL* curl) {
  for (const char* folder : {"/apex/com.android.conscrypt/cacerts",
                             "/system/etc/security/cacerts"}) {
    if (QFileInfo(QLatin1String(folder)).isDir()) {
      curl_easy_setopt(curl, CURLOPT_CAPATH, folder);
      return;
    }
  }
  const QStringList bundles{
      qEnvironmentVariable("PREFIX") + QLatin1String("/etc/tls/cert.pem"),
      QStringLiteral("/etc/pki/tls/certs/ca-bundle.crt"),
      QStringLiteral("/etc/ssl/certs/ca-certificates.crt")};
  for (const QString& bundle : bundles) {
    if (QFileInfo(bundle).isFile()) {
      curl_easy_setopt(curl, CURLOPT_CAINFO, bundle.toLocal8Bit().constData());
      return;
    }
  }
}

}  // namespace

QByteArray get(const QUrl& url, qint64 max_bytes) {
  static std::once_flag initialized;
  std::call_once(initialized, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
  if (url.scheme() != QLatin1String("https") &&
      url.scheme() != QLatin1String("http")) {
    return QByteArray();
  }
  CURL* curl = curl_easy_init();
  if (!curl) return QByteArray();
  Body body;
  body.limit = max_bytes;
  const QByteArray address = url.toEncoded();
  curl_easy_setopt(curl, CURLOPT_URL, address.constData());
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
  curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);  // Worker threads.
  curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
  curl_easy_setopt(curl, CURLOPT_USERAGENT, "MediaPlayer (libcurl)");
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
  useCertificates(curl);
  const CURLcode result = curl_easy_perform(curl);
  if (result != CURLE_OK) {
    qWarning("imagefetch: %s: %s", address.constData(),
             curl_easy_strerror(result));
    body.bytes.clear();
  }
  curl_easy_cleanup(curl);
  return body.bytes;
}

QImage decodeWebp(const QByteArray& data) {
  // libwebp takes the bytes as uint8_t.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const auto* bytes = reinterpret_cast<const uint8_t*>(data.constData());
  const auto size = static_cast<size_t>(data.size());
  int width = 0;
  int height = 0;
  if (!WebPGetInfo(bytes, size, &width, &height) || width <= 0 || height <= 0) {
    return QImage();
  }
  QImage image(width, height, QImage::Format_RGBA8888);
  if (image.isNull() ||
      !WebPDecodeRGBAInto(bytes, size, image.bits(),
                          static_cast<size_t>(image.sizeInBytes()),
                          static_cast<int>(image.bytesPerLine()))) {
    return QImage();
  }
  return image;
}

QImage fetch(const QUrl& url) {
  const QByteArray data = get(url);
  if (data.isEmpty()) return QImage();
  // "RIFF", the size, "WEBP".
  if (data.size() > 12 && data.startsWith("RIFF") && data.mid(8, 4) == "WEBP") {
    return decodeWebp(data);
  }
  return QImage::fromData(data);
}

}  // namespace imagefetch
