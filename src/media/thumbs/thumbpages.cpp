// SPDX-License-Identifier: BSD-3-Clause

#include "thumbpages.h"

#include <owl/image/image.h>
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
#include <cstring>
#include <span>
#include <utility>
#include <vector>

#include "gpuastc.h"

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

namespace {
/** A file's bytes as KtxImg reads them; empty when it can't be read. */
std::vector<std::byte> readBytes(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {};
  const QByteArray bytes = file.readAll();
  std::vector<std::byte> out(static_cast<std::size_t>(bytes.size()));
  // QByteArray's chars and std::byte are both bytes
  if (!out.empty()) std::memcpy(out.data(), bytes.constData(), out.size());
  return out;
}

/** file, made by an encoder, written as key's page; its bytes, or why not. */
std::expected<qint64, QString> written(const QString& dir, const QString& key,
                                       const owl::texture::KtxImgResult& file) {
  if (!file) {
    return std::unexpected(QString::fromStdString(file.error().message));
  }
  const std::span<const std::byte> bytes = file->bytes();
  // QByteArray takes chars: the same size as std::byte
  const QByteArray out(std::bit_cast<const char*>(bytes.data()),
                       static_cast<qsizetype>(bytes.size()));
  if (!write(path(dir, key), out)) {
    return std::unexpected(QStringLiteral("can't write the page"));
  }
  return out.size();
}
}  // namespace

std::expected<owl::texture::KtxTex, Miss> load(const QString& dir,
                                               const QString& key, int side,
                                               QSize source,
                                               owl::texture::Gpu gpu) {
  const QString page = find(dir, key);
  if (page.isEmpty()) return std::unexpected(Miss::kNone);
  const auto file = owl::texture::KtxImg::read(readBytes(page));
  if (!file) {
    QFile::remove(page);
    return std::unexpected(Miss::kBroken);
  }
  const int have = std::max(file->size().width, file->size().height);
  if (pageSide(side, have, source)) return std::unexpected(Miss::kTooSmall);
  auto levels =
      file->transcode(gpu, static_cast<std::uint32_t>(std::max(side, 1)));
  if (!levels) {
    QFile::remove(page);
    return std::unexpected(Miss::kBroken);
  }
  return std::move(*levels);
}

std::expected<qint64, QString> keep(const QString& dir, const QString& key,
                                    const QImage& image, Encoder encoder) {
  if (image.isNull()) return std::unexpected(QStringLiteral("no picture"));
  // owl::image's pixels: premultiplied RGBA, rows from the top, packed
  const QImage rgba =
      image.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
  owl::image::Pixels pixels =
      owl::image::Pixels::make({rgba.width(), rgba.height()});
  const auto row = static_cast<std::size_t>(rgba.width()) * 4;
  for (int y = 0; y < rgba.height(); ++y) {
    std::memcpy(pixels.row(y), rgba.constScanLine(y), row);
  }
  if (encoder == Encoder::kGpu) {
    auto levels = GpuAstc::shared().encodePyramid(std::move(pixels));
    if (!levels) return std::unexpected(levels.error());
    return written(dir, key, owl::texture::KtxImg::store(*levels));
  }
  if (encoder == Encoder::kThisCore || encoder == Encoder::kSmall) {
    const bool small = encoder == Encoder::kSmall;
    const auto levels =
        owl::texture::compress(pixels, small ? owl::texture::Gpu::kAstc8x8
                                             : owl::texture::Gpu::kAstc4x4);
    if (!levels) {
      return std::unexpected(QString::fromStdString(levels.error().message));
    }
    constexpr int kQuickZstd = 3;
    constexpr int kSmallZstd = 12;
    return written(
        dir, key,
        owl::texture::KtxImg::store(*levels, small ? kSmallZstd : kQuickZstd));
  }
  return written(dir, key, owl::texture::KtxImg::encode(pixels));
}

QImage toImage(const owl::texture::KtxTex& texture) {
  if (texture.format() != owl::texture::Gpu::kRgba8 ||
      texture.levels().empty()) {
    return {};
  }
  const owl::texture::Level& first = texture.levels().front();
  QImage image(static_cast<int>(first.width), static_cast<int>(first.height),
               QImage::Format_RGBA8888_Premultiplied);
  const auto row = static_cast<std::size_t>(first.width) * 4;
  for (int y = 0; y < image.height(); ++y) {
    std::memcpy(image.scanLine(y),
                first.bytes.data() + static_cast<std::size_t>(y) * row, row);
  }
  return image;
}

bool moveFolder(const QString& from, const QString& to) {
  if (!QFileInfo(from).isDir() || QFileInfo::exists(to)) return false;
  return QDir().mkpath(QFileInfo(to).absolutePath()) && QDir().rename(from, to);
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
