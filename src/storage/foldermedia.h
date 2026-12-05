// SPDX-License-Identifier: BSD-3-Clause

#ifndef FOLDERMEDIA_H
#define FOLDERMEDIA_H

#include <QList>
#include <QUrl>

namespace owl::storage {

/**
 * The videos, audio files and pictures directly in folder (mediaKindOf), in
 * natural name order ("ep2" before "ep10", naturalCompare): what "Add
 * folder" and "Play next" on a folder put in the playlist. A content://
 * tree (the folder picker's, Termux's place) is read in one query to its
 * provider on Android; anything else through QDirListing. Taken out of
 * PlayerSession on 2026-10-24 so the host tests reach it.
 */
QList<QUrl> mediaInFolder(const QUrl& folder);

}  // namespace owl::storage

#endif  // FOLDERMEDIA_H
