// SPDX-License-Identifier: BSD-3-Clause

#ifndef POSTIMPORT_H
#define POSTIMPORT_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include "gallerydl.h"
#include "posttags.h"
#include "tagfile.h"

namespace owl::library::database {
class MediaDb;
}  // namespace owl::library::database

namespace owl::library::post {

/** A file of an image board's post, imported. */
struct ImportedFile {
  QString path;        /**< Where it is now. */
  int tags = 0;        /**< How many tags the post has. */
  bool inFile = false; /**< Written inside the file (else in the app only). */
  /**
   * The write in place failed on a format that takes tags: the file may be
   * damaged, so it is downloaded again (the user's call, 2026-11-25: "if it
   * gets corrupted, download it again"), its tags then in the app only.
   */
  bool redownload = false;
};
struct Import {
  QList<ImportedFile> files;
  QString error;
};

/**
 * A post's files, downloaded: for each, the SHA-256 of the file as it came,
 * info's tags written into it (TagFile), moved (move) into videoFolder
 * (videos, GIFs, audio) or pictureFolder under a name no file there has,
 * and the post kept in db. On a worker thread.
 * writeTags false: the tags go to db only, the file untouched (a file
 * downloaded again after a damaged write). how: in place for a file just
 * downloaded (it can come again: no whole copy of a video), kSafe for one
 * the user kept (DownloadManager::fillTags()), which a failed write leaves
 * as it was, so it is never downloaded again.
 */
Import importPost(const QStringList& files, const PostInfo& info,
                  const QString& videoFolder, const QString& pictureFolder,
                  owl::library::database::MediaDb* db, bool move = true,
                  bool writeTags = true, TagWrite how = TagWrite::kInPlace);

/**
 * What gallery-dl brought (the fallback): each file's .json beside it read
 * for its info, imported as above (writeTags too), then the run's folder
 * removed. typedTags, when not empty, stand in for the .json's tags: its
 * tags come without their types (tags=false), the API's with them.
 */
Import importGalleryRun(const owl::connection::gallery::gallerydl::Run& run,
                        const QUrl& post, const QString& videoFolder,
                        const QString& pictureFolder,
                        owl::library::database::MediaDb* db,
                        bool writeTags = true,
                        const QList<PostTag>& typedTags = {});

}  // namespace owl::library::post

#endif  // POSTIMPORT_H
