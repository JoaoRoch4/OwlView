// SPDX-License-Identifier: BSD-3-Clause

#include "embeddedtags.h"

#include <stl/fileinfo/tags.h>

#include <QFile>
#include <string>

namespace owl::library::database {

std::optional<QList<owl::library::post::PostTag>> embeddedTags(
    const QString& path) {
  // The path as the file system has its bytes, as the InfoReader passes it.
  const std::string location = QFile::encodeName(path).toStdString();
  const std::optional<stl::fileinfo::TagData> data =
      stl::fileinfo::readTags(location);
  if (!data) return std::nullopt;
  QList<owl::library::post::PostTag> tags;
  tags.reserve(static_cast<qsizetype>(data->tags.size()));
  for (const stl::fileinfo::Tag& tag : data->tags) {
    tags.append(
        {QString::fromStdString(tag.ns), QString::fromStdString(tag.name)});
  }
  return tags;
}

}  // namespace owl::library::database
