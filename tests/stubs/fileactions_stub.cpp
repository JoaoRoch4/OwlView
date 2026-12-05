// SPDX-License-Identifier: BSD-3-Clause

#include "fileactions_stub.h"

#include <QFileInfo>

namespace owl::storage {

QList<FileAction> FileActions::actionsFor(
    const QUrl& /*url*/, int /*list_row*/,
    owl::library::MediaList* /*list*/) const {
  return {FileAction{.key = QStringLiteral("info"),
                     .text = QStringLiteral("Info"),
                     .icon = {},
                     .ask = {},
                     .question = {},
                     .danger = false}};
}

QString FileActions::fileName(const QUrl& url) const {
  return QFileInfo(url.path()).fileName();
}

void FileActions::run(const QString& key, const QUrl& url, int /*list_row*/,
                      const QString& /*name*/,
                      owl::library::MediaList* /*list*/) {
  ran.append(key + QLatin1Char(' ') + url.toString());
}

}  // namespace owl::storage
