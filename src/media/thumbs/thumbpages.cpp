// SPDX-License-Identifier: BSD-3-Clause

#include "thumbpages.h"

#include <owl/texture/texture.h>

#include <QDir>
#include <QDirListing>
#include <QFile>
#include <QFileInfo>
#include <QLatin1Char>
#include <QTimeZone>
#include <algorithm>
#include <bit>
#include <cstddef>
#include <span>
#include <vector>

namespace owl::media::thumbs::thumbpages {

namespace {
/** A request rounded up to kStep, between kStep and kMax. */
constexpr int stepped(int requested) {
  const int up = (std::max(requested, 1) + kStep - 1) / kStep * kStep;
  return std::clamp(up, kStep, kMax);
}
static_assert(stepped(1) == 64);
static_assert(stepped(64) == 64);
static_assert(stepped(65) == 128);
static_assert(stepped(300) == 320);
static_assert(stepped(5000) == 2048);

/** A page of the old formats, or a write of one cut short. */
bool isOldPage(const QString& name) {
  return name.endsWith(QStringLiteral(".bmp")) ||
         name.endsWith(QStringLiteral(".webp")) ||
         name.endsWith(QStringLiteral(".part"));
}
}  // namespace

QString path(const QString& dir, const QString& key) {
  return dir + QLatin1Char('/') + key + QStringLiteral(".ktx2");
}

QString find(const QString& dir, const QString& key) {
  QString page = path(dir, key);
  return QFileInfo::exists(page) ? page : QString();
}

std::optional<int> base(const QByteArray& bytes) {
  // KtxImg reads from a byte vector; QByteArray's chars are bytes too
  const std::span chars(bytes.constData(),
                        static_cast<std::size_t>(bytes.size()));
  std::vector<std::byte> file(chars.size());
  std::ranges::transform(chars, file.begin(),
                         [](char c) { return std::bit_cast<std::byte>(c); });
  const auto page = owl::texture::KtxImg::read(std::move(file));
  if (!page) return std::nullopt;
  return std::max(page->size().width, page->size().height);
}

std::optional<int> pageSide(int requested, int have, QSize source) {
  int side = stepped(requested);
  if (source.isValid())
    side = std::min(side, std::max(source.width(), source.height()));
  if (have >= side) return std::nullopt;
  return side;
}

int removeOld(const QString& dir) {
  int gone = 0;
  for (const QDirListing::DirEntry& entry :
       QDirListing(dir, QDirListing::IteratorFlag::FilesOnly)) {
    if (isOldPage(entry.fileName()) && QFile::remove(entry.filePath())) ++gone;
  }
  QDir().rmdir(dir);  // only when it is empty: anything else in it stays
  return gone;
}

QString path(const QString& dir, const QString& key, int level, bool webp) {
  return dir + QLatin1Char('/') + key + QLatin1Char('-') +
         QString::number(level) +
         (webp ? QStringLiteral(".webp") : QStringLiteral(".bmp"));
}

QString find(const QString& dir, const QString& key, int level,
             bool prefer_webp) {
  for (const bool webp : {prefer_webp, !prefer_webp}) {
    QString page = path(dir, key, level, webp);
    if (QFileInfo::exists(page)) return page;
  }
  return {};
}

bool write(const QString& path, const QByteArray& bytes) {
  if (bytes.isEmpty()) return false;
  const QString part = path + QStringLiteral(".part");
  QFile file(part);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
      file.write(bytes) != bytes.size()) {
    file.remove();
    return false;
  }
  file.close();
  QFile::remove(path);
  return QFile::rename(part, path);
}

int removeBefore(const QString& dir, const QDateTime& cutoff) {
  int gone = 0;
  for (const QDirListing::DirEntry& entry :
       QDirListing(dir, QDirListing::IteratorFlag::FilesOnly)) {
    const QString name = entry.fileName();
    const bool page = isOldPage(name) || name.endsWith(QStringLiteral(".ktx2"));
    if (page && entry.lastModified(QTimeZone::UTC) < cutoff &&
        QFile::remove(entry.filePath())) {
      ++gone;
    }
  }
  return gone;
}

}  // namespace owl::media::thumbs::thumbpages
