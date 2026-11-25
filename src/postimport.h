// SPDX-License-Identifier: BSD-3-Clause

#ifndef POSTIMPORT_H
#define POSTIMPORT_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include "gallerydl.h"
#include "posttags.h"

class MediaDb;

// A file of an image board's post, imported.
struct ImportedFile {
  QString path;         // Where it is now.
  int tags = 0;         // How many tags the post has.
  bool inFile = false;  // Written inside the file (else in the app only).
};
struct Import {
  QList<ImportedFile> files;
  QString error;
};

// A post's files, downloaded: for each, the SHA-256 of the file as it came,
// info's tags written into it (TagFile), moved (move) into videoFolder
// (videos, GIFs, audio) or pictureFolder under a name no file there has,
// and the post kept in db. On a worker thread.
Import importPost(const QStringList& files, const PostInfo& info,
                  const QString& videoFolder, const QString& pictureFolder,
                  MediaDb* db, bool move = true);

// What gallery-dl brought (the fallback): each file's .json beside it read
// for its info, imported as above, then the run's folder removed.
Import importGalleryRun(const gallerydl::Run& run, const QUrl& post,
                        const QString& videoFolder,
                        const QString& pictureFolder, MediaDb* db);

#endif  // POSTIMPORT_H
