// SPDX-License-Identifier: BSD-3-Clause

#include "posttags.h"

QString PostTag::text() const { return {}; }

QStringList PostInfo::creators() const { return {}; }

std::optional<PostInfo> postInfoFromJson(const QByteArray&, const QUrl&) {
  return std::nullopt;
}

PostTag postTagFromText(const QString&) { return {}; }

std::optional<BoardTitle> boardTitle(const QString&) { return std::nullopt; }

QUrl postUrlFor(const QString&, const QString&) { return {}; }
