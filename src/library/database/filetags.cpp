// SPDX-License-Identifier: BSD-3-Clause

#include "filetags.h"

#include <stl/fileinfo/tags.h>

#include <QByteArray>
#include <QFile>
#include <cstddef>
#include <optional>
#include <string_view>

namespace owl::library::database {

QList<owl::library::post::PostTag> readFileTags(const QString& path) {
  // The path as the file system keeps its bytes.
  const QByteArray location = QFile::encodeName(path);
  const std::optional<stl::fileinfo::TagData> data =
      stl::fileinfo::readTags(std::string_view(
          location.constData(), static_cast<std::size_t>(location.size())));
  QList<owl::library::post::PostTag> tags;
  if (!data) return tags;
  tags.reserve(static_cast<qsizetype>(data->tags.size()));
  // A tag's namespace is the tags table's type, empty for a general one.
  for (const stl::fileinfo::Tag& tag : data->tags) {
    tags.append(
        {QString::fromStdString(tag.ns), QString::fromStdString(tag.name)});
  }
  return tags;
}

}  // namespace owl::library::database
