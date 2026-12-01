// SPDX-License-Identifier: BSD-3-Clause

#include "curlcerts.h"

#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <mutex>

namespace curlcerts {

void init() {
  static std::once_flag initialized;
  std::call_once(initialized, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

void use(CURL* curl) {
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

}  // namespace curlcerts
