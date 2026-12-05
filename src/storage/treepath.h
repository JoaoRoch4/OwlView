// SPDX-License-Identifier: BSD-3-Clause

#ifndef TREEPATH_H
#define TREEPATH_H

#include <QString>
#include <optional>

namespace owl::storage {

/**
 * The path of a folder Android's folder picker chose, when it is on the
 * phone's own storage: the picker answers with a tree URI such as
 * content://com.android.externalstorage.documents/tree/primary%3AMovies,
 * and the downloads write by path (yt-dlp and libcurl), which the app may
 * do anywhere there with "All files access". storage_root is that storage
 * (FileBrowser::storagePath()). None for an SD card, another app's provider
 * (Termux's) or anything else.
 */
std::optional<QString> treeUriPath(const QString& tree_uri,
                                   const QString& storage_root);

}  // namespace owl::storage

#endif  // TREEPATH_H
