// SPDX-License-Identifier: BSD-3-Clause
// The tests' FileBrowser::storagePath: the real FileBrowser lists folders
// through Android's ContentResolver; what DownloadManager asks of it is only
// where the phone's storage is (its Download folder below it).

#include <QDir>
#include <QStandardPaths>

#include "filebrowser.h"

namespace owl::storage {

QString FileBrowser::storagePath() {
  return QStandardPaths::writableLocation(QStandardPaths::TempLocation);
}

}  // namespace owl::storage
