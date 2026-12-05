// SPDX-License-Identifier: BSD-3-Clause

#include "medialist.h"

namespace owl::library {

QHash<int, QByteArray> MediaList::roleNames() const {
  return {{kSourceRole, "source"},     {kNameRole, "name"},
          {kIsMovieRole, "isMovie"},   {kThumbnailRole, "thumbnail"},
          {kDurationRole, "duration"}, {kAspectRole, "aspect"},
          {kExtRole, "ext"},           {kKindRole, "kind"},
          {kIsLinkRole, "isLink"}};
}

}  // namespace owl::library

#include "moc_medialist.cpp"  // IWYU pragma: keep
