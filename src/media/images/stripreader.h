// SPDX-License-Identifier: BSD-3-Clause

#ifndef STRIPREADER_H
#define STRIPREADER_H

#include <qqmlregistration.h>

#include <QImage>
#include <QObject>
#include <QQuickAsyncImageProvider>
#include <QQuickImageResponse>
#include <QSize>
#include <QString>
#include <QUrl>
#include <atomic>
#include <cstddef>
#include <expected>
#include <list>
#include <memory>
#include <optional>
#include <vector>

#include "owl/async/worker.h"
#include "owl/texture/texture.h"
#include "threadsafety.h"

/**
 * @file
 * A long picture (a comic's or a webtoon's strip) read in blocks of 256 rows
 * at the width it is shown, top to bottom in one pass (the user, 2026-12-20:
 * "faz o decodificador de png ler só as linhas da faixa", then "faz um leitor
 * em c++ que constroi em blocos de 256"). Qt's PNG reader decoded the whole
 * file for every strip asked (394 MB for a 3512 x 28063 one) and its reader
 * thread takes the newest request first; here a PNG's rows are read only
 * once, from where the last block stopped (owl::image), and the lowest block
 * asked goes first. ComicView and LongPicture ask for the blocks as
 * `image://strip/<source>/<width>/<height>/<index>` (StripImages.block()).
 */
namespace owl::media::images {

/** The rows of a block, at the width the picture is shown. */
inline constexpr int kStripRows = 256;

/** One block: the picture's file, its size as shown, which block. */
struct StripKey {
  QString file;   /**< A local path, or a content:// URI. */
  int width = 0;  /**< The picture's width as shown, in pixels. */
  int height = 0; /**< Its height as shown. */
  int index = 0;  /**< The block, from the top. */
  bool operator==(const StripKey&) const = default;
};

class StripResponse;

/**
 * A block as kept and shown: its pixels, or, while the GPU samples ASTC,
 * its one ASTC 4x4 level made on the GPU (GpuAstc, 2026-12-20: "usar as
 * threads da gpu com o opengl para o transcode"), a quarter of the bytes in
 * memory and on the GPU.
 */
struct StripBlock {
  QImage image;
  std::shared_ptr<const owl::texture::KtxTex> astc;

  [[nodiscard]] bool isNull() const {
    return image.isNull() && astc == nullptr;
  }
  /** What it holds in memory. */
  [[nodiscard]] qint64 bytes() const;
};
struct OpenPicture;

/**
 * Makes the blocks, on a thread of its own, and keeps the last ones made (a
 * scroll back up doesn't read the file over). Requests from any thread.
 */
class StripReader {
 public:
  StripReader();
  ~StripReader();
  StripReader(const StripReader&) = delete;
  StripReader& operator=(const StripReader&) = delete;

  /** The one every engine's provider shares. The GUI thread. */
  static std::shared_ptr<StripReader> shared();

  /** How many blocks a picture height rows tall is cut into. */
  static constexpr int blockCount(int height) {
    return height <= 0 ? 0 : (height + kStripRows - 1) / kStripRows;
  }
  /**
   * Block index of source shown width x height pixels as an address; empty
   * when source isn't a file (a link) or there is no such block.
   */
  static QUrl address(const QUrl& source, int width, int height, int index);
  /** The provider's id (the address past its provider) as a block. */
  static std::optional<StripKey> keyOf(const QString& id);

  /** Asks key's block for response: at once when kept, else made. */
  void request(StripResponse* response, const StripKey& key);
  /** Drops response's request while it waits; one being made comes. */
  void cancel(StripResponse* response);

  /** Blocks decoded from a file so far. */
  [[nodiscard]] int made() const;
  /** Reads that began above where the last one of the file stopped. */
  [[nodiscard]] int restarts() const;
  /** The most bytes a decoder held in one read (owl::image's peak). */
  [[nodiscard]] std::size_t peakBytes() const;

 private:
  /** A request waiting for its block. */
  struct Waiting {
    StripKey key;
    StripResponse* response = nullptr;
  };
  /** A block made. */
  struct Kept {
    StripKey key;
    StripBlock block;
  };

  void pump();
  StripKey next() const OWL_REQUIRES(mutex_);
  StripBlock keptBlock(const StripKey& key) OWL_REQUIRES(mutex_);
  void keep(const StripKey& key, const StripBlock& block) OWL_REQUIRES(mutex_);
  std::expected<StripBlock, QString> make(const StripKey& key);
  std::expected<QImage, QString> byRows(OpenPicture& picture,
                                        const StripKey& key);
  std::expected<QImage, QString> whole(OpenPicture* picture,
                                       const StripKey& key);
  QImage cut(const QImage& whole, const StripKey& key);
  OpenPicture* open(const QString& file);
  void noteMade(OpenPicture& picture, const StripKey& key, bool astc);

  mutable owl::core::Mutex mutex_;
  std::vector<Waiting> waiting_ OWL_GUARDED_BY(mutex_);
  std::list<Kept> kept_ OWL_GUARDED_BY(mutex_); /**< The newest first. */
  qint64 kept_bytes_ OWL_GUARDED_BY(mutex_) = 0;
  bool pumping_ OWL_GUARDED_BY(mutex_) = false; /**< A pump is posted. */
  StripKey last_ OWL_GUARDED_BY(mutex_);        /**< The block made last. */
  int made_ OWL_GUARDED_BY(mutex_) = 0;
  int restarts_ OWL_GUARDED_BY(mutex_) = 0;
  std::size_t peak_ OWL_GUARDED_BY(mutex_) = 0;
  /** The worker's own: the files open, the newest first. */
  std::vector<std::unique_ptr<OpenPicture>> open_;
  /** Last: destroyed first, it joins before what its tasks touch goes. */
  owl::async::Worker worker_{"strips"};
};

/** One request of QML's for a block: finished once, from any thread. */
class StripResponse : public QQuickImageResponse {
 public:
  explicit StripResponse(std::shared_ptr<StripReader> reader);

  QQuickTextureFactory* textureFactory() const override;
  QString errorString() const override { return error_; }
  void cancel() override;

  /** The first call wins; later ones do nothing. */
  void finish(const StripBlock& block, const QString& error = QString());

 private:
  std::shared_ptr<StripReader> reader_; /**< Lives while a response does. */
  StripBlock block_;
  QString error_;
  std::atomic<bool> finished_ = false;
};

/** Hands QML's `image://strip/` requests to the reader. */
class StripProvider : public QQuickAsyncImageProvider {
 public:
  explicit StripProvider(std::shared_ptr<StripReader> reader);

  QQuickImageResponse* requestImageResponse(
      const QString& id, const QSize& requested_size) override;

 private:
  std::shared_ptr<StripReader> reader_;
};

/** The blocks' addresses, for QML. */
class StripImages : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(int rows READ rows CONSTANT FINAL)

 public:
  using QObject::QObject;

  /** The rows of a block (kStripRows). */
  [[nodiscard]] int rows() const { return kStripRows; }
  /** StripReader::address(), for a delegate. */
  Q_INVOKABLE static QUrl block(const QUrl& source, int width, int height,
                                int index);
};

}  // namespace owl::media::images

#endif  // STRIPREADER_H
