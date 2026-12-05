// SPDX-License-Identifier: BSD-3-Clause

#include "fileinfo.h"

#include <QDateTime>
#include <QDirListing>
#include <QFileInfo>
#include <QLocale>
#include <QMimeDatabase>
#include <QMimeType>

#include "filebrowser.h"
#include "mediaentry.h"
#include "timetext.h"

namespace owl::storage {

namespace {

owl::presentation::ui::InfoRow line(const QString& label,
                                    const QString& value) {
  return {label, value};
}

/** Where path is, for the user: "Storage/Movies", not /storage/emulated/0/…. */
QString shownPath(const QString& path) {
  const QString storage = FileBrowser::storagePath();
  if (path == storage) return FileInfo::tr("Storage");
  if (path.startsWith(storage + QLatin1Char('/'))) {
    return FileInfo::tr("Storage") + path.mid(storage.size());
  }
  return path;
}

QList<owl::presentation::ui::InfoRow> rowsOf(const QUrl& url,
                                             qint64 duration_ms) {
  QList<owl::presentation::ui::InfoRow> lines;
  if (!url.isLocalFile()) {  // A link, or a content:// file.
    lines.append(line(FileInfo::tr("Name"),
                      owl::library::database::sources::nameOf(url)));
    lines.append(line(FileInfo::tr("Address"), url.toDisplayString()));
    return lines;
  }
  const QString path = url.toLocalFile();
  const QFileInfo file(path);
  lines.append(line(FileInfo::tr("Name"), file.fileName()));
  lines.append(line(FileInfo::tr("Folder"), shownPath(file.absolutePath())));
  if (!file.exists()) {
    lines.append(line(FileInfo::tr("State"), FileInfo::tr("Not found")));
    return lines;
  }
  if (file.isDir()) {
    // Counted, not listed: entryList() also sorted them all.
    int count = 0;
    for (const auto& entry :
         QDirListing(path, QDirListing::IteratorFlag::IncludeHidden)) {
      Q_UNUSED(entry);
      ++count;
    }
    lines.append(line(FileInfo::tr("Type"), FileInfo::tr("Folder")));
    lines.append(line(FileInfo::tr("Contents"),
                      FileInfo::tr("%n item(s)", nullptr, count)));
  } else {
    const QMimeType type = QMimeDatabase().mimeTypeForFile(file);
    lines.append(line(FileInfo::tr("Type"), QStringLiteral("%1 (%2)").arg(
                                                type.comment(), type.name())));
    lines.append(
        line(FileInfo::tr("Size"), QLocale().formattedDataSize(file.size())));
    if (duration_ms > 0) {
      lines.append(line(FileInfo::tr("Duration"),
                        owl::presentation::ui::clockText(duration_ms)));
    }
  }
  lines.append(
      line(FileInfo::tr("Modified"),
           QLocale().toString(file.lastModified(), QLocale::ShortFormat)));
  if (file.fileName().startsWith(QLatin1Char('.'))) {
    lines.append(line(FileInfo::tr("Hidden"), FileInfo::tr("Yes")));
  }
  lines.append(line(FileInfo::tr("Path"), path));
  return lines;
}

}  // namespace

FileInfo::FileInfo(QObject* parent) : owl::presentation::ui::Info(parent) {}

FileInfo::~FileInfo() { waitForGathering(); }

void FileInfo::setDurationMs(qint64 duration_ms) {
  if (duration_ms == duration_ms_) return;
  duration_ms_ = duration_ms;
  emit durationMsChanged();
  refresh();
}

QList<owl::presentation::ui::InfoSection> FileInfo::gather(const QUrl& url) {
  if (url.isEmpty()) return {};
  return {owl::presentation::ui::InfoSection{tr("File"),
                                             rowsOf(url, duration_ms_)}};
}

}  // namespace owl::storage

#include "moc_fileinfo.cpp"  // IWYU pragma: keep
