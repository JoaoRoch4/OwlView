// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIAENTRY_H
#define MEDIAENTRY_H

#include <QString>
#include <QUrl>
#include <QVariant>

#include "mediakind.h"

/**
 * @file
 * What describes one medium in a list, and the questions every part of the
 * app asks of a source (its name, whether it is under a folder, whether it is
 * a link), kept out of any one list: the playlists, the history and the
 * online list each hold their own entries and none includes another's header.
 */
namespace owl::library::database::sources {

/**
 * A source's file name: a web link's is the media file it names
 * (linkFileName(); a page's, the whole URL), a file's or a content:// URI's
 * the last segment of its path, decoded (content:// URIs end in an encoded
 * document id); else the whole URL.
 */
QString nameOf(const QUrl& source);
/** Whether source is the local file at path, or under that folder. */
bool isAt(const QUrl& source, const QString& path);
/**
 * A source that is neither a local file nor a content:// document: a link
 * (http, https, rtsp…), which the online list keeps.
 */
bool isLink(const QUrl& source);
/** The key a source is known by (PositionBook, the lists' repeats). */
QString keyOf(const QUrl& source);

struct Entry {
  QUrl source;
  QString name;
  /**
   * From the name, once (a MIME lookup each time the list asked made every
   * row's kind and extension cost one).
   */
  owl::media::formats::MediaKind kind = owl::media::formats::MediaKind::kNone;
  QString ext; /**< "mp4"; "mp4" for a link too. */
  bool movie = true;
  qint64 duration_ms = -1;
  QString title; /**< A link's, from its page; it shows instead of name. */
  double aspect = 0;
};

/**
 * An entry for source with what ThumbService's page table knows already; it
 * asks for the rest, learnt in the background (learnFacts).
 */
Entry entryFor(const QUrl& source, qint64 duration_ms = -1,
               const QString& title = QString(), double aspect = 0);
/**
 * What ThumbService knows of entry's source now; true when its shape or
 * length changed.
 */
bool learnFacts(Entry& entry);

}  // namespace owl::library::database::sources

#endif  // MEDIAENTRY_H
