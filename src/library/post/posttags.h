// SPDX-License-Identifier: BSD-3-Clause

#ifndef POSTTAGS_H
#define POSTTAGS_H

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <optional>

namespace owl::library::post {

/**
 * An image board's tag, Hydrus-style: a namespace (creator, series,
 * character, meta, rating; empty for a general tag) and the name as the
 * board writes it (blue_sky).
 */
struct PostTag {
  QString ns;
  QString name;
  bool operator==(const PostTag&) const = default;
  /** "ns:name", or the name alone for a general tag. */
  QString text() const;
};

/**
 * What gallery-dl's --write-metadata says of a post (the .json beside the
 * file), the tags by namespace.
 */
struct PostInfo {
  QString site; /**< gallery-dl's category: rule34, gelbooru, safebooru. */
  QString id;
  QUrl post;   /**< The post's page (the script's trigger, not the .json). */
  QUrl source; /**< Where the board says it came from; may be empty. */
  QUrl file;   /**< The file's own link on the board. */
  QString md5;
  QList<PostTag> tags;
  /** The creator: tags' names, in order. */
  QStringList creators() const;
};

/** The .json gallery-dl wrote, for the post at post; none if it isn't one. */
std::optional<PostInfo> postInfoFromJson(const QByteArray& json,
                                         const QUrl& post);

/**
 * A tag read back from a file: "ns:name" is namespaced only for the five
 * namespaces above ("re:zero" stays a general tag).
 */
PostTag postTagFromText(const QString& text);

/** The title the Image Board Helper gives a download. It is `<site> <id>`. */
struct BoardTitle {
  QString site;
  QString id;
};
std::optional<BoardTitle> boardTitle(const QString& title);

/**
 * A post's page on a Gelbooru 0.2 board: site is the host the script sends
 * (rule34.xxx), or rule34 as the title writes it.
 */
QUrl postUrlFor(const QString& site, const QString& id);

/**
 * A Gelbooru 0.2 post's page as postUrlFor() makes it, whatever else its
 * link carries (the search it was opened from, `&tags=…`), so one post has
 * one address (the user, 2026-12-22: "ainda está tendo vários downloads
 * repetidos"); any other link as it is.
 */
QUrl canonicalPost(const QUrl& page);

}  // namespace owl::library::post

#endif  // POSTTAGS_H
