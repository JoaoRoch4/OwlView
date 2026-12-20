// SPDX-License-Identifier: BSD-3-Clause

#include "stripreader.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImageIOHandler>
#include <QImageReader>
#include <QIODevice>
#include <QQuickTextureFactory>
#include <QStringList>
#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdint>
#include <span>
#include <thread>
#include <utility>

#include "addresses.h"
#include "applogcalls.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"
#include "owl/image/orientation.h"

namespace owl::media::images {

namespace {

/** Blocks kept past this many bytes let the oldest go. */
constexpr qint64 kKeptBytes = qint64{64} << 20;
/**
 * How long the first request of a burst waits for the rest: a list makes
 * its delegates in one go, and Qt's reader thread hands them over newest
 * first, so the lowest block of the burst is known only after it.
 */
constexpr std::chrono::milliseconds kGather{15};
/** Files kept open between blocks (the tile's and the player's). */
constexpr std::size_t kOpenFiles = 2;

/** owl::image's pixels as a QImage that owns them (no copy). */
QImage imageOfPixels(owl::image::Pixels pixels) {
  const auto size = pixels.size;
  const auto stride = static_cast<qsizetype>(pixels.stride);
  std::byte* data = pixels.data.release();
  // QImage's constructor takes the bytes as uchar
  return {std::bit_cast<uchar*>(data),
          size.width,
          size.height,
          stride,
          QImage::Format_RGBA8888_Premultiplied,
          [](void* info) { delete[] static_cast<std::byte*>(info); },
          data};
}

/** The file source names, or empty for a link. */
QString fileOf(const QUrl& source) {
  if (source.isLocalFile()) return source.toLocalFile();
  if (source.scheme() == QLatin1String("content")) return source.toString();
  return {};
}

/** Whether a and b are blocks of the same picture at the same size. */
bool samePicture(const StripKey& a, const StripKey& b) {
  return a.file == b.file && a.width == b.width && a.height == b.height;
}

/** The first row as stored of the view's row (stored rows over shown). */
int storedRow(std::int64_t row, int stored, int shown) {
  return static_cast<int>(row * stored / shown);
}

/** The rows of block key.index as shown: [first, first + count). */
struct BlockRows {
  int first = 0;
  int count = 0;
};
BlockRows rowsOf(const StripKey& key) {
  const int first = key.index * kStripRows;
  return {first, std::min(kStripRows, key.height - first)};
}

}  // namespace

/** A file open for its blocks: the bytes (mapped) and their decoder. */
struct OpenPicture {
  QString file;
  QFile handle;
  QByteArray bytes; /**< The file read, when it can't be mapped. */
  /** Over the mapping or bytes: declared after them, it goes first. */
  std::unique_ptr<owl::image::Decoder> decoder;
  QString failure;  /**< Why owl::image couldn't read it (Qt does). */
  int next_row = 0; /**< The stored row after the last read. */
  QElapsedTimer since;
  bool told_first = false;
};

StripReader::StripReader() = default;

StripReader::~StripReader() = default;

std::shared_ptr<StripReader> StripReader::shared() {
  static std::weak_ptr<StripReader> one;
  std::shared_ptr<StripReader> reader = one.lock();
  if (!reader) {
    reader = std::make_shared<StripReader>();
    one = reader;
  }
  return reader;
}

QUrl StripReader::address(const QUrl& source, int width, int height,
                          int index) {
  if (fileOf(source).isEmpty() || width <= 0 || height <= 0 || index < 0 ||
      index >= blockCount(height)) {
    return {};
  }
  // Base64url: no '/', and QML's own decoding of the URL leaves it alone.
  const QString name = QString::fromLatin1(
      source.toString(QUrl::FullyEncoded)
          .toUtf8()
          .toBase64(QByteArray::Base64UrlEncoding |
                    QByteArray::OmitTrailingEquals));
  return QUrl(QStringLiteral(OWL_STRIP_URL) + name + QLatin1Char('/') +
              QString::number(width) + QLatin1Char('/') +
              QString::number(height) + QLatin1Char('/') +
              QString::number(index));
}

std::optional<StripKey> StripReader::keyOf(const QString& id) {
  const QStringList parts = id.split(QLatin1Char('/'));
  if (parts.size() != 4) return std::nullopt;
  const auto decoded = QByteArray::fromBase64Encoding(
      parts[0].toLatin1(), QByteArray::Base64UrlEncoding |
                               QByteArray::AbortOnBase64DecodingErrors);
  if (!decoded) return std::nullopt;
  StripKey key;
  key.file = fileOf(QUrl(QString::fromUtf8(*decoded), QUrl::StrictMode));
  bool numbers[3] = {false, false, false};
  key.width = parts[1].toInt(&numbers[0]);
  key.height = parts[2].toInt(&numbers[1]);
  key.index = parts[3].toInt(&numbers[2]);
  if (key.file.isEmpty() || !numbers[0] || !numbers[1] || !numbers[2] ||
      key.width <= 0 || key.height <= 0 || key.index < 0 ||
      key.index >= blockCount(key.height)) {
    return std::nullopt;
  }
  return key;
}

void StripReader::request(StripResponse* response, const StripKey& key) {
  QImage image;
  bool start = false;
  {
    const owl::core::MutexLocker lock(&mutex_);
    image = keptImage(key);
    if (image.isNull()) {
      waiting_.push_back({key, response});
      start = !pumping_;
      pumping_ = true;
    }
  }
  if (!image.isNull()) {
    response->finish(image);
    return;
  }
  if (start) worker_.post([this] { pump(); });
}

void StripReader::cancel(StripResponse* response) {
  bool dropped = false;
  {
    const owl::core::MutexLocker lock(&mutex_);
    dropped = std::erase_if(waiting_, [response](const Waiting& waiting) {
                return waiting.response == response;
              }) > 0;
  }
  // One being made finishes by itself.
  if (dropped) response->finish(QImage(), QStringLiteral("cancelled"));
}

int StripReader::made() const {
  const owl::core::MutexLocker lock(&mutex_);
  return made_;
}

int StripReader::restarts() const {
  const owl::core::MutexLocker lock(&mutex_);
  return restarts_;
}

std::size_t StripReader::peakBytes() const {
  const owl::core::MutexLocker lock(&mutex_);
  return peak_;
}

/**
 * The worker: the waiting blocks one by one, the lowest of a picture first,
 * the picture made last before the others (its file goes on from where it
 * stopped), until none waits.
 */
void StripReader::pump() {
  std::this_thread::sleep_for(kGather);
  for (;;) {
    StripKey key;
    std::vector<StripResponse*> responses;
    QImage image;
    {
      const owl::core::MutexLocker lock(&mutex_);
      if (waiting_.empty()) {
        pumping_ = false;
        return;
      }
      key = next();
      std::erase_if(waiting_, [&key, &responses](const Waiting& waiting) {
        if (waiting.key != key) return false;
        responses.push_back(waiting.response);
        return true;
      });
      // Asked again while it was being made.
      image = keptImage(key);
    }
    QString error;
    if (image.isNull()) {
      auto made = make(key);
      if (made) {
        image = std::move(*made);
      } else {
        error = made.error();
        owl::core::applog::warning(owl::core::applog::kMedia,
                                   "strips: block {} of {} failed: {}",
                                   key.index, QFileInfo(key.file).fileName(),
                                   error);
      }
    }
    for (StripResponse* response : responses) response->finish(image, error);
  }
}

/**
 * The block to make next: of the picture made last while one of it waits,
 * else of the one asked first; its lowest block.
 */
StripKey StripReader::next() const {
  const bool goOn = std::ranges::any_of(waiting_, [this](const Waiting& w) {
    return samePicture(w.key, last_);
  });
  const StripKey picture = goOn ? last_ : waiting_.front().key;
  StripKey lowest;
  lowest.index = -1;
  for (const Waiting& waiting : waiting_) {
    if (!samePicture(waiting.key, picture)) continue;
    if (lowest.index < 0 || waiting.key.index < lowest.index) {
      lowest = waiting.key;
    }
  }
  return lowest;
}

/** The kept image of key (now the newest), or a null one. */
QImage StripReader::keptImage(const StripKey& key) {
  const auto found = std::ranges::find_if(
      kept_, [&key](const Kept& kept) { return kept.key == key; });
  if (found == kept_.end()) return {};
  kept_.splice(kept_.begin(), kept_, found);
  return kept_.front().image;
}

/** Keeps image as key's block, the oldest let go past kKeptBytes. */
void StripReader::keep(const StripKey& key, const QImage& image) {
  const auto found = std::ranges::find_if(
      kept_, [&key](const Kept& kept) { return kept.key == key; });
  if (found != kept_.end()) {
    kept_bytes_ -= found->image.sizeInBytes();
    kept_.erase(found);
  }
  kept_.push_front({key, image});
  kept_bytes_ += image.sizeInBytes();
  while (kept_bytes_ > kKeptBytes && kept_.size() > 1) {
    kept_bytes_ -= kept_.back().image.sizeInBytes();
    kept_.pop_back();
  }
}

/** The worker: key's block from its file, kept. */
std::expected<QImage, QString> StripReader::make(const StripKey& key) {
  OpenPicture* picture = open(key.file);
  if (picture == nullptr) return whole(nullptr, key);
  std::expected<QImage, QString> image;
  if (!picture->decoder) {
    image = whole(picture, key);
  } else if (picture->decoder->regions() &&
             picture->decoder->orientation() ==
                 owl::image::Orientation::kNormal) {
    image = byRows(*picture, key);
  } else {
    // Read as a whole (a GIF, an AVIF…) or turned: the whole picture once.
    image = whole(picture, key);
  }
  if (!image) return image;
  {
    const owl::core::MutexLocker lock(&mutex_);
    keep(key, *image);
    last_ = key;
    ++made_;
    if (picture->decoder) {
      peak_ = std::max(peak_, picture->decoder->peakBytes());
    }
  }
  noteMade(*picture, key);
  return image;
}

/**
 * The block's rows of the file and no more, scaled as they come: a PNG
 * goes on from the row the last block stopped at.
 */
std::expected<QImage, QString> StripReader::byRows(OpenPicture& picture,
                                                   const StripKey& key) {
  owl::image::Decoder& decoder = *picture.decoder;
  const owl::image::Size stored = decoder.size();
  const BlockRows rows = rowsOf(key);
  const int top = storedRow(rows.first, stored.height, key.height);
  const bool last = rows.first + rows.count >= key.height;
  const int bottom = std::max(
      top + 1, last ? stored.height
                    : storedRow(rows.first + rows.count, stored.height,
                                key.height));
  // Never larger than stored: the scaler picks the nearest pixel when it
  // grows, the GPU smooths a narrow picture shown wider.
  const owl::image::Size out{std::min(key.width, stored.width),
                             std::min(rows.count, bottom - top)};
  if (top < picture.next_row) {
    const owl::core::MutexLocker lock(&mutex_);
    ++restarts_;
  }
  auto pixels = decoder.read({0, top, stored.width, bottom - top}, out);
  if (!pixels) {
    picture.next_row = 0;
    return std::unexpected(QString::fromStdString(pixels.error().message));
  }
  picture.next_row = bottom;
  return imageOfPixels(std::move(*pixels));
}

/**
 * The whole picture at the view's size (turned as shown), cut into every
 * block, all kept: by owl::image when it reads the file (picture), else by
 * Qt (a HEIC, a BMP…).
 */
std::expected<QImage, QString> StripReader::whole(OpenPicture* picture,
                                                  const StripKey& key) {
  QImage shown;
  if (picture != nullptr && picture->decoder) {
    owl::image::Decoder& decoder = *picture->decoder;
    const owl::image::Size stored = decoder.size();
    const bool sideways = owl::image::sideways(decoder.orientation());
    const int across = sideways ? key.height : key.width;
    const int down = sideways ? key.width : key.height;
    auto pixels =
        decoder.read({0, 0, stored.width, stored.height},
                     {std::min(across, stored.width),
                      std::min(down, stored.height)});
    if (!pixels) {
      return std::unexpected(QString::fromStdString(pixels.error().message));
    }
    shown = imageOfPixels(
        owl::image::turned(std::move(*pixels), decoder.orientation()));
  } else {
    QImageReader reader(key.file);
    reader.setAutoTransform(true);
    const QSize stored = reader.size();
    if (stored.isEmpty()) return std::unexpected(reader.errorString());
    const bool sideways =
        (reader.transformation() & QImageIOHandler::TransformationRotate90) !=
        0;
    // The scaled size is as stored: Qt turns the picture after.
    const QSize want = sideways ? QSize(key.height, key.width)
                                : QSize(key.width, key.height);
    reader.setScaledSize(want.boundedTo(stored));
    shown = reader.read();
    if (shown.isNull()) return std::unexpected(reader.errorString());
  }
  return cut(shown, key);
}

/** shown cut at the rows of a view key.height tall, every block kept. */
QImage StripReader::cut(const QImage& shown, const StripKey& key) {
  const int count = blockCount(key.height);
  std::vector<QImage> blocks;
  blocks.reserve(static_cast<std::size_t>(count));
  for (int index = 0; index < count; ++index) {
    const BlockRows rows = rowsOf({key.file, key.width, key.height, index});
    const int top = storedRow(rows.first, shown.height(), key.height);
    const bool last = index + 1 == count;
    const int bottom = last ? shown.height()
                            : storedRow(rows.first + rows.count,
                                        shown.height(), key.height);
    blocks.push_back(shown.copy(0, top, shown.width(),
                                std::max(1, bottom - top)));
  }
  const owl::core::MutexLocker lock(&mutex_);
  // The wanted one kept last: the newest, let go last.
  for (int index = 0; index < count; ++index) {
    if (index == key.index) continue;
    keep({key.file, key.width, key.height, index},
         blocks[static_cast<std::size_t>(index)]);
  }
  return blocks[static_cast<std::size_t>(key.index)];
}

/**
 * The worker: file open (the one open already, else opened, the oldest
 * closed past kOpenFiles); null when it can't be read at all.
 */
OpenPicture* StripReader::open(const QString& file) {
  const auto found = std::ranges::find_if(
      open_, [&file](const auto& picture) { return picture->file == file; });
  if (found != open_.end()) {
    std::rotate(open_.begin(), found, found + 1);
    return open_.front().get();
  }
  auto picture = std::make_unique<OpenPicture>();
  picture->file = file;
  picture->since.start();
  picture->handle.setFileName(file);
  if (!picture->handle.open(QIODevice::ReadOnly)) return nullptr;
  const qint64 size = picture->handle.size();
  std::span<const std::byte> bytes;
  if (uchar* mapped = picture->handle.map(0, size); mapped != nullptr) {
    // The mapping's bytes, as owl::image takes them
    bytes = {std::bit_cast<const std::byte*>(mapped),
             static_cast<std::size_t>(size)};
  } else {
    picture->bytes = picture->handle.readAll();
    bytes = std::as_bytes(std::span(picture->bytes.constData(),
                                    static_cast<std::size_t>(
                                        picture->bytes.size())));
  }
  auto decoder = owl::image::open(bytes);
  if (decoder) {
    picture->decoder = std::move(*decoder);
    const owl::image::Size size_as_stored = picture->decoder->size();
    owl::core::applog::info(
        owl::core::applog::kMedia, "strips: {} {}x{} {}, read by {}",
        QFileInfo(file).fileName(), size_as_stored.width,
        size_as_stored.height, picture->decoder->format(),
        picture->decoder->regions() ? "rows" : "the whole picture");
  } else {
    picture->failure = QString::fromStdString(decoder.error().message);
    owl::core::applog::info(owl::core::applog::kMedia,
                            "strips: {} by Qt ({})",
                            QFileInfo(file).fileName(), picture->failure);
  }
  open_.insert(open_.begin(), std::move(picture));
  if (open_.size() > kOpenFiles) open_.pop_back();
  return open_.front().get();
}

/** The log: the first block of a file, and its last. */
void StripReader::noteMade(OpenPicture& picture, const StripKey& key) {
  const QString name = QFileInfo(key.file).fileName();
  if (!picture.told_first) {
    picture.told_first = true;
    owl::core::applog::info(
        owl::core::applog::kMedia,
        "strips: first block of {} ({} blocks of {} rows at {}x{}) in {} ms",
        name, blockCount(key.height), kStripRows, key.width, key.height,
        picture.since.elapsed());
  }
  if (key.index + 1 == blockCount(key.height)) {
    owl::core::applog::info(
        owl::core::applog::kMedia,
        "strips: down to the last block of {} in {} ms ({} made, {} "
        "restarts, peak {} KB)",
        name, picture.since.elapsed(), made(), restarts(),
        peakBytes() / 1024);
  }
}

StripResponse::StripResponse(std::shared_ptr<StripReader> reader)
    : reader_(std::move(reader)) {}

QQuickTextureFactory* StripResponse::textureFactory() const {
  return QQuickTextureFactory::textureFactoryForImage(image_);
}

void StripResponse::cancel() { reader_->cancel(this); }

void StripResponse::finish(const QImage& image, const QString& error) {
  if (finished_.exchange(true)) return;
  image_ = image;
  error_ = image.isNull() && error.isEmpty() ? QStringLiteral("no picture")
                                             : error;
  emit finished();
}

StripProvider::StripProvider(std::shared_ptr<StripReader> reader)
    : QQuickAsyncImageProvider(), reader_(std::move(reader)) {}

QQuickImageResponse* StripProvider::requestImageResponse(
    const QString& id, const QSize& /*requested_size*/) {
  auto* response = new StripResponse(reader_);
  const std::optional<StripKey> key = StripReader::keyOf(id);
  if (!key) {
    response->finish(QImage(), QStringLiteral("not a block: ") + id);
    return response;
  }
  reader_->request(response, *key);
  return response;
}

QUrl StripImages::block(const QUrl& source, int width, int height,
                        int index) {
  return StripReader::address(source, width, height, index);
}

}  // namespace owl::media::images

#include "moc_stripreader.cpp"  // IWYU pragma: keep
