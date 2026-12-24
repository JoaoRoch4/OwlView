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

QList<FileAction> FileActions::actionsForMany(
    const QList<QUrl>& sources) const {
  if (sources.isEmpty()) return {};
  const auto one = [](const char* key, const char* icon, bool confirm) {
    return FileAction{.key = QString::fromLatin1(key),
                      .text = QString::fromLatin1(key),
                      .icon = QString::fromLatin1(icon),
                      .ask = confirm ? QStringLiteral("confirm") : QString(),
                      .question = {},
                      .danger = false};
  };
  return {one("copy", "copy", false), one("trash", "trash", true),
          one("hide", "", false)};
}

void FileActions::runMany(const QString& key, const QList<QUrl>& sources) {
  QStringList words{key};
  for (const QUrl& source : sources) words.append(source.toString());
  ran.append(words.join(QLatin1Char(' ')));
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
