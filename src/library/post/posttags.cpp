// SPDX-License-Identifier: BSD-3-Clause

#include "posttags.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStringView>
#include <QUrlQuery>
#include <algorithm>
#include <array>
#include <cstdint>
#include <rfl/json.hpp>
#include <string>
#include <type_traits>
#include <variant>

#include "webaddresses.h"

namespace owl::library::post {

namespace {

/** The namespaces a "ns:name" read back from a file may name. */
constexpr std::array kNamespaces{u"creator", u"series", u"character", u"meta",
                                 u"rating"};

/**
 * gallery-dl's --write-metadata .json (reflect-cpp), the fields read; the
 * rest is ignored. gelbooru writes the id as a number, the Gelbooru 0.2
 * boards as text; a board may write a null source.
 */
struct GalleryDlPost {
  std::string category;
  std::optional<std::variant<std::int64_t, std::string>> id;
  std::string md5;
  std::string rating;
  std::optional<std::string> source;
  std::string file_url;
  std::string tags;
  std::string tags_artist;
  std::string tags_character;
  std::string tags_copyright;
  std::string tags_metadata;
  std::string tags_general;
};

/** gallery-dl's lists, in the order the tags are kept, and their namespace. */
struct TagList {
  std::string GalleryDlPost::* field;
  const char* ns;
};
constexpr std::array<TagList, 5> kLists{
    {{&GalleryDlPost::tags_artist, "creator"},
     {&GalleryDlPost::tags_character, "character"},
     {&GalleryDlPost::tags_copyright, "series"},
     {&GalleryDlPost::tags_metadata, "meta"},
     {&GalleryDlPost::tags_general, ""}}};

QString text(const std::string& value) {
  return QString::fromStdString(value).trimmed();
}

QString ratingWord(const QString& rating) {
  const QString r = rating.toLower();
  // How a board spells a rating, and the word the app keeps: a table, not a
  // ladder of ifs (the user, 2026-12-07: "procure por pilhas de if e
  // substitua por variant com ponteiro de função ou lambda e array
  // constexpr").
  struct Spelling {
    QStringView spelling;
    QStringView word;
  };
  // The user's choice (2026-11-25): one word for what is safe. A Gelbooru
  // 0.2 board's letter s is "safe" there.
  static constexpr auto kSpellings = std::to_array<Spelling>({
      {u"g", u"safe"},
      {u"s", u"safe"},
      {u"general", u"safe"},
      {u"safe", u"safe"},
      {u"sensitive", u"sensitive"},
      {u"q", u"questionable"},
      {u"questionable", u"questionable"},
      {u"e", u"explicit"},
      {u"explicit", u"explicit"},
  });
  const auto found = std::ranges::find_if(
      kSpellings,
      [&r](const Spelling& spelling) { return r == spelling.spelling; });
  return found == kSpellings.end() ? r : found->word.toString();
}

}  // namespace

QString PostTag::text() const {
  return ns.isEmpty() ? name : ns + QLatin1Char(':') + name;
}

QStringList PostInfo::creators() const {
  QStringList names;
  for (const PostTag& tag : tags) {
    if (tag.ns == u"creator") names.append(tag.name);
  }
  return names;
}

std::optional<PostInfo> postInfoFromJson(const QByteArray& json,
                                         const QUrl& post) {
  const auto read =
      rfl::json::read<GalleryDlPost, rfl::DefaultIfMissing>(json.toStdString());
  if (!read) return std::nullopt;
  const GalleryDlPost& board = *read;
  PostInfo info;
  info.site = text(board.category);
  if (board.id) {
    info.id = std::visit(
        [](const auto& id) {
          if constexpr (std::is_same_v<std::decay_t<decltype(id)>,
                                       std::string>) {
            return text(id);
          } else {
            return QString::number(id);
          }
        },
        *board.id);
  }
  info.post = post;
  info.md5 = text(board.md5).toLower();
  if (board.source && !board.source->empty()) {
    info.source = QUrl(text(*board.source));
  }
  if (!board.file_url.empty()) info.file = QUrl(text(board.file_url));
  // A name comes once, in the first list that has it; what only the whole
  // list (tags) has is general.
  QSet<QString> seen;
  const auto add = [&](const QString& names, const QString& ns) {
    for (const QString& name :
         names.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
      if (seen.contains(name)) continue;
      seen.insert(name);
      info.tags.append(PostTag{ns, name});
    }
  };
  for (const TagList& list : kLists) {
    add(text(board.*list.field), QLatin1String(list.ns));
  }
  add(text(board.tags), QString());
  if (const QString rating = text(board.rating); !rating.isEmpty()) {
    info.tags.append(PostTag{QStringLiteral("rating"), ratingWord(rating)});
  }
  return info;
}

PostTag postTagFromText(const QString& text) {
  const qsizetype colon = text.indexOf(QLatin1Char(':'));
  if (colon > 0) {
    const QStringView prefix = QStringView(text).left(colon);
    for (const char16_t* ns : kNamespaces) {
      if (prefix == QStringView(ns)) {
        return PostTag{prefix.toString(), text.mid(colon + 1)};
      }
    }
  }
  return PostTag{QString(), text};
}

std::optional<BoardTitle> boardTitle(const QString& title) {
  static const QRegularExpression kTitle(QStringLiteral("^(\\S+) (\\d+)$"));
  const QRegularExpressionMatch match = kTitle.match(title);
  if (!match.hasMatch()) return std::nullopt;
  return BoardTitle{match.captured(1), match.captured(2)};
}

QUrl postUrlFor(const QString& site, const QString& id) {
  static const QHash<QString, QString> kHosts{
      {QStringLiteral("rule34"), QStringLiteral(OWL_RULE34_HOST)},
      {QStringLiteral("gelbooru"), QStringLiteral(OWL_GELBOORU_HOST)},
      {QStringLiteral("safebooru"), QStringLiteral(OWL_SAFEBOORU_HOST)}};
  const QString host =
      site.contains(QLatin1Char('.')) ? site : kHosts.value(site);
  if (host.isEmpty() || id.isEmpty()) return {};
  return QUrl(QStringLiteral(OWL_BOARD_POST_URL).arg(host, id));
}

QUrl canonicalPost(const QUrl& page) {
  const QUrlQuery query(page);
  if (query.queryItemValue(QStringLiteral("page")) != u"post" ||
      query.queryItemValue(QStringLiteral("s")) != u"view") {
    return page;
  }
  const QUrl made =
      postUrlFor(page.host(), query.queryItemValue(QStringLiteral("id")));
  return made.isEmpty() ? page : made;
}

}  // namespace owl::library::post
