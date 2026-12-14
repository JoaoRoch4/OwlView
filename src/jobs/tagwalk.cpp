// SPDX-License-Identifier: BSD-3-Clause

#include "tagwalk.h"

#include <QDir>
#include <QDirListing>
#include <QFileInfo>
#include <QList>

#include "mediakind.h"

namespace owl::jobs::tagwalk {

QStringList mediaUnder(const QString& root, const std::atomic_bool& stop) {
  const QString top = QDir::cleanPath(QFileInfo(root).absoluteFilePath());
  QStringList found;
  QStringList folders{top};  // Still to list, a stack.
  while (!folders.isEmpty() && !stop) {
    const QString folder = folders.takeLast();
    for (const QDirListing::DirEntry& entry :
         QDirListing(folder, QDirListing::IteratorFlag::ExcludeOther)) {
      if (stop) break;
      const QString name = entry.fileName();
      if (name.startsWith(QLatin1Char('.'))) continue;
      if (entry.isDir()) {
        // Not through a link: Termux's home and its rootfs point at each
        // other, and a link back up would never end.
        if (entry.isSymLink() ||
            (folder == top && name == QLatin1String("Android"))) {
          continue;
        }
        folders.append(entry.filePath());
        continue;
      }
      if (entry.isFile() && owl::media::formats::mediaKindOf(name) !=
                                owl::media::formats::MediaKind::kNone) {
        found.append(entry.filePath());
      }
    }
  }
  found.sort();
  return found;
}

}  // namespace owl::jobs::tagwalk
