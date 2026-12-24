// SPDX-License-Identifier: BSD-3-Clause

#ifndef LINKANSWER_H
#define LINKANSWER_H

#include <QList>
#include <QString>
#include <QUrl>
#include <expected>

/**
 * @file
 * What yt-dlp prints of a page, read (LinkResolver asks it): the stream or
 * the two that play it, or the pages of a list.
 */
namespace owl::connection::link {

/** What plays a page. */
struct LinkAnswer {
  QUrl url;   /**< The player's: both, or the picture when audio has its own. */
  QUrl audio; /**< The sound, a file apart (YouTube in HD); else empty. */
  QString title;
  qint64 duration_ms = -1; /**< -1: unknown (a live stream). */
  QUrl thumbnail;      /**< kSquare in its fragment: a song's, cut square. */
  QString artist;      /**< Or whose channel it is. */
  bool direct = false; /**< The page was a media file itself. */
  QString format; /**< yt-dlp's name for it, and its protocol: the log's. */
  QString protocol;
};

/** A page of a list. */
struct LinkListEntry {
  QUrl page;
  QString title;
  qint64 duration_ms = -1;
  QUrl thumbnail;

  friend bool operator==(const LinkListEntry&, const LinkListEntry&) = default;
};

/** YouTube's and YouTube Music's playlists and albums, as they come. */
struct LinkList {
  QString title;
  QUrl cover; /**< An album's, square; empty for a playlist. */
  QList<LinkListEntry> entries;
};

/**
 * yt-dlp's --print for readAnswer(), and for readList(): a line a page, then
 * one for the list itself.
 */
extern const char* const kAnswerPrint;
extern const char* const kListPrint;
extern const char* const kListItselfPrint;

/**
 * The fragment of a picture's address whose middle square is what counts:
 * YouTube shows a song as a 16:9 picture with the album's cover in the middle
 * (ThumbService cuts it).
 */
inline constexpr char kSquare[] = "square";

/**
 * Whether page is a list of others: YouTube's `/playlist` and YouTube Music's
 * albums (`/browse/`). A video opened from a list (`/watch` with a `list`) is
 * that video alone.
 */
bool isListPage(const QUrl& page);

/** The error is said for the user, translated. */
std::expected<LinkAnswer, QString> readAnswer(const QString& output);

/** Without what can't play (a private or deleted video) and any repeated. */
LinkList readList(const QString& output);

}  // namespace owl::connection::link

#endif  // LINKANSWER_H
