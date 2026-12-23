// SPDX-License-Identifier: BSD-3-Clause

#include "curlcerts.h"

#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <mutex>

#include "pathaddresses.h"

namespace owl::connection::web::curlcerts {

void init() {
  static std::once_flag initialized;
  std::call_once(initialized, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

void use(CURL* curl) {
  for (const char* folder : {OWL_CA_FOLDER_CONSCRYPT, OWL_CA_FOLDER_SYSTEM}) {
    if (QFileInfo(QLatin1String(folder)).isDir()) {
      curl_easy_setopt(curl, CURLOPT_CAPATH, folder);
      return;
    }
  }
  const QStringList bundles{
      qEnvironmentVariable("PREFIX") + QLatin1String(OWL_PREFIX_CA_BUNDLE),
      QStringLiteral(OWL_CA_BUNDLE_FEDORA),
      QStringLiteral(OWL_CA_BUNDLE_DEBIAN)};
  for (const QString& bundle : bundles) {
    if (QFileInfo(bundle).isFile()) {
      curl_easy_setopt(curl, CURLOPT_CAINFO, bundle.toLocal8Bit().constData());
      return;
    }
  }
}

}  // namespace owl::connection::web::curlcerts
