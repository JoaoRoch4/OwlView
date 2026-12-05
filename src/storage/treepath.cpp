// SPDX-License-Identifier: BSD-3-Clause

#include "treepath.h"

#include <QLatin1String>
#include <QStringList>
#include <QUrl>

#include "addresses.h"

namespace owl::storage {

std::optional<QString> treeUriPath(const QString& tree_uri,
                                   const QString& storage_root) {
  const QUrl uri(tree_uri);
  if (uri.scheme() != QLatin1String("content") ||
      uri.host() != QLatin1String(OWL_STORAGE_AUTHORITY)) {
    return std::nullopt;
  }
  // /tree/<document id>, the id percent-encoded: "primary%3AMovies%2FIBH".
  static const QLatin1String kTree("/tree/");
  const QString path = uri.path(QUrl::FullyEncoded);
  if (!path.startsWith(kTree)) return std::nullopt;
  const QString id = QUrl::fromPercentEncoding(
      path.mid(kTree.size()).section(u'/', 0, 0).toUtf8());
  // "primary" is the phone's own storage; an SD card is its volume's id.
  static const QLatin1String kPrimary(OWL_STORAGE_PRIMARY);
  if (!id.startsWith(kPrimary)) return std::nullopt;
  const QString relative = id.mid(kPrimary.size());
  if (relative.split(u'/').contains(QStringLiteral(".."))) return std::nullopt;
  return relative.isEmpty() ? storage_root : storage_root + u'/' + relative;
}

}  // namespace owl::storage
