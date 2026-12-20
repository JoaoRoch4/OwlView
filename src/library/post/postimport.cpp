// SPDX-License-Identifier: BSD-3-Clause

#include "postimport.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "linkname.h"
#include "mediadb.h"
#include "mediakind.h"
#include "tagfile.h"

namespace owl::library::post {

namespace {

QString sha256Of(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {};
  QCryptographicHash hash(QCryptographicHash::Sha256);
  hash.addData(&file);
  return QString::fromLatin1(hash.result().toHex());
}

/**
 * Videos, GIFs and audio with the videos, the rest with the pictures, as the
 * downloads go (DownloadManager::fetchCurl).
 */
QString folderFor(const QString& path, const QString& videoFolder,
                  const QString& pictureFolder) {
  const QString name = QFileInfo(path).fileName();
  const owl::media::formats::MediaKind kind =
      owl::media::formats::mediaKindOf(name);
  const bool gif = name.endsWith(QStringLiteral(".gif"), Qt::CaseInsensitive);
  return kind == owl::media::formats::MediaKind::kVideo ||
                 kind == owl::media::formats::MediaKind::kAudio || gif
             ? videoFolder
             : pictureFolder;
}

/** name in folder, or "name (2).ext" and on until one is free. */
QString freePath(const QString& folder, const QString& name) {
  const QDir dir(folder);
  if (!QFileInfo::exists(dir.filePath(name))) return dir.filePath(name);
  const QFileInfo info(name);
  const QString suffix =
      info.suffix().isEmpty() ? QString() : QLatin1Char('.') + info.suffix();
  for (int n = 2;; ++n) {
    const QString candidate = dir.filePath(QStringLiteral("%1 (%2)%3")
                                               .arg(info.completeBaseName())
                                               .arg(n)
                                               .arg(suffix));
    if (!QFileInfo::exists(candidate)) return candidate;
  }
}

/**
 * from to to, across file systems too (the app's data to the shared storage).
 */
bool moveFile(const QString& from, const QString& to) {
  if (QFile::rename(from, to)) return true;
  if (!QFile::copy(from, to)) return false;
  QFile::remove(from);
  return true;
}

}  // namespace

Import importPost(const QStringList& files, const PostInfo& info,
                  const QString& videoFolder, const QString& pictureFolder,
                  owl::library::database::MediaDb* db, bool move, bool write,
                  TagWrite how) {
  Import result;
  for (const QString& file : files) {
    if (!QFileInfo::exists(file)) {
      result.error = QStringLiteral("%1 is gone").arg(file);
      continue;
    }
    // The hash of the file as it came, before the tags change its bytes.
    const QString sha256 = sha256Of(file);
    QString path = file;
    if (move) {
      const QString folder = folderFor(file, videoFolder, pictureFolder);
      QDir().mkpath(folder);
      path = freePath(folder, owl::connection::link::storageSafeName(
                                  QFileInfo(file).fileName()));
      if (!moveFile(file, path)) {
        result.error = QStringLiteral("couldn't move %1").arg(file);
        continue;
      }
    }
    // Written where it stays (a .xmp beside an AVIF goes with it).
    const bool in_file = write && writeTags(path, info, how);
    // A failed write in place on a format that takes tags may have damaged
    // it (a safe one put the file back as it was).
    const TagFormat format = tagFormatOf(path);
    const bool redownload = write && how == TagWrite::kInPlace && !in_file &&
                            format != TagFormat::kNone &&
                            format != TagFormat::kXmpSidecar;
    if (db) {
      db->putPost(
          owl::library::database::MediaDb::KeptPost{path, sha256, info});
    }
    result.files.append(ImportedFile{path, static_cast<int>(info.tags.size()),
                                     in_file, redownload});
  }
  return result;
}

Import importGalleryRun(const owl::connection::gallery::gallerydl::Run& run,
                        const QUrl& post, const QString& videoFolder,
                        const QString& pictureFolder,
                        owl::library::database::MediaDb* db, bool write,
                        const QList<PostTag>& typedTags) {
  Import result;
  for (const QString& file : run.files) {
    // Each file's own .json, else the run's one.
    const QString beside = file + QStringLiteral(".json");
    QFile json(QFileInfo::exists(beside) ? beside : run.metadata);
    std::optional<PostInfo> info = json.open(QIODevice::ReadOnly)
                                       ? postInfoFromJson(json.readAll(), post)
                                       : std::nullopt;
    if (!info) {
      result.error = QStringLiteral("no metadata for %1").arg(file);
      continue;
    }
    if (!typedTags.isEmpty()) info->tags = typedTags;
    const Import one =
        importPost({file}, *info, videoFolder, pictureFolder, db, true, write);
    result.files.append(one.files);
    if (!one.error.isEmpty()) result.error = one.error;
  }
  // The .json was a temporary cache: the run's folder goes with it.
  // Only a folder the run named: never one made of an empty path.
  QString folder;
  if (!run.files.isEmpty()) {
    folder = QFileInfo(run.files.front()).absolutePath();
  } else if (!run.metadata.isEmpty()) {
    folder = QFileInfo(run.metadata).absolutePath();
  }
  if (!folder.isEmpty()) QDir(folder).removeRecursively();
  return result;
}

}  // namespace owl::library::post
