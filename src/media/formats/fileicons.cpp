// SPDX-License-Identifier: BSD-3-Clause

#include "fileicons.h"

#include <QByteArray>
#include <QLatin1StringView>
#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

#include "rawformats.h"

namespace owl::media::formats {

namespace {

struct TypeIcon {
  std::string_view extension;
  QLatin1StringView icon;
};

/** The types with an icon of their own; the cameras' are kRawFormats. */
constexpr auto kTypeIcons = std::to_array<TypeIcon>({
    {"wmv", QLatin1StringView("film")},
    {"mpeg", QLatin1StringView("film")},
    {"mpg", QLatin1StringView("film")},
    {"mkv", QLatin1StringView("cone")},
    {"wav", QLatin1StringView("wave")},
    {"png", QLatin1StringView("png")},
    {"gif", QLatin1StringView("gif")},
    {"svg", QLatin1StringView("vector")},
    {"svgz", QLatin1StringView("vector")},
    {"tif", QLatin1StringView("tiff")},
    {"tiff", QLatin1StringView("tiff")},
    {"ico", QLatin1StringView("ico")},
    {"icns", QLatin1StringView("ico")},
});

/** Every other file's: a link's and an unknown one's are a video's. */
QLatin1StringView iconOfKind(ItemKind::Kind kind) {
  switch (kind) {
    case ItemKind::Audio:
      return QLatin1StringView("music");
    case ItemKind::Image:
      return QLatin1StringView("picture");
    case ItemKind::None:
    case ItemKind::Video:
    case ItemKind::Link:
    case ItemKind::Folder:
      break;
  }
  return QLatin1StringView("video");
}

}  // namespace

QString FileIcons::nameOf(const QString& extension,
                          owl::media::formats::ItemKind::Kind kind) {
  const QByteArray lower = extension.toLower().toLatin1();
  const std::string_view key(lower.constData(),
                             static_cast<std::size_t>(lower.size()));
  const auto* own = std::ranges::find(kTypeIcons, key, &TypeIcon::extension);
  if (own != kTypeIcons.end()) return own->icon;
  if (std::ranges::binary_search(kRawFormats, key)) {
    return QStringLiteral("raw");
  }
  if (kind == ItemKind::None && !extension.isEmpty()) {
    kind = itemKindOf(mediaKindOf(QStringLiteral("a.") + extension));
  }
  return iconOfKind(kind);
}

QString FileIcons::kindOf(const QString& extension,
                          owl::media::formats::ItemKind::Kind kind) {
  if (extension.compare(QLatin1StringView("gif"), Qt::CaseInsensitive) == 0) {
    return QStringLiteral("gif");
  }
  if (kind == ItemKind::None && !extension.isEmpty()) {
    kind = itemKindOf(mediaKindOf(QStringLiteral("a.") + extension));
  }
  static constexpr auto kKinds =
      std::to_array<std::pair<ItemKind::Kind, QLatin1StringView>>(
          {{ItemKind::Video, QLatin1StringView("video")},
           {ItemKind::Image, QLatin1StringView("image")}});
  const auto* found =
      std::ranges::find(kKinds, kind, &decltype(kKinds)::value_type::first);
  return found != kKinds.end() ? QString(found->second) : QString();
}

}  // namespace owl::media::formats

#include "moc_fileicons.cpp"  // IWYU pragma: keep
