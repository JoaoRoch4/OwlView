// SPDX-License-Identifier: BSD-3-Clause

#include "posttags.h"

#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QVariant>
#include <array>

namespace {

// The namespaces a "ns:name" read back from a file may name.
constexpr std::array kNamespaces{u"creator", u"series", u"character", u"meta",
                                 u"rating"};

// gallery-dl's lists, in the order the tags are kept, and their namespace.
struct TagList {
  const char* field;
  const char* ns;
};
constexpr std::array<TagList, 5> kLists{{{"tags_artist", "creator"},
                                         {"tags_character", "character"},
                                         {"tags_copyright", "series"},
                                         {"tags_metadata", "meta"},
                                         {"tags_general", ""}}};

// A field as text, whether the board wrote a string or a number (gelbooru's
// id).
QString text(const QJsonObject& object, const char* key) {
  return object.value(QLatin1String(key)).toVariant().toString().trimmed();
}

QString ratingWord(const QString& rating) {
  const QString r = rating.toLower();
  // The user's choice (2026-11-25): one word for what is safe. A Gelbooru
  // 0.2 board's letter s is "safe" there.
  if (r == u"g" || r == u"s" || r == u"general" || r == u"safe") {
    return QStringLiteral("safe");
  }
  if (r == u"sensitive") return QStringLiteral("sensitive");
  if (r == u"q" || r == u"questionable") return QStringLiteral("questionable");
  if (r == u"e" || r == u"explicit") return QStringLiteral("explicit");
  return r;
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
  const QJsonDocument document = QJsonDocument::fromJson(json);
  if (!document.isObject()) return std::nullopt;
  const QJsonObject object = document.object();
  PostInfo info;
  info.site = text(object, "category");
  info.id = text(object, "id");
  info.post = post;
  info.md5 = text(object, "md5").toLower();
  if (const QString source = text(object, "source"); !source.isEmpty()) {
    info.source = QUrl(source);
  }
  if (const QString file = text(object, "file_url"); !file.isEmpty()) {
    info.file = QUrl(file);
  }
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
    add(text(object, list.field), QLatin1String(list.ns));
  }
  add(text(object, "tags"), QString());
  if (const QString rating = text(object, "rating"); !rating.isEmpty()) {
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
      {QStringLiteral("rule34"), QStringLiteral("rule34.xxx")},
      {QStringLiteral("gelbooru"), QStringLiteral("gelbooru.com")},
      {QStringLiteral("safebooru"), QStringLiteral("safebooru.org")}};
  const QString host =
      site.contains(QLatin1Char('.')) ? site : kHosts.value(site);
  if (host.isEmpty() || id.isEmpty()) return {};
  return QUrl(QStringLiteral("https://%1/index.php?page=post&s=view&id=%2")
                  .arg(host, id));
}
