// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBPAGES_H
#define THUMBPAGES_H

#include <owl/texture/texture.h>

#include <QByteArray>
#include <QDateTime>
#include <QImage>
#include <QSize>
#include <QString>
#include <QtTypes>
#include <cstdint>
#include <expected>
#include <optional>

/**
 * @file
 * The thumbnails' pages on disk (ThumbService): each source's picture at a
 * level, in dir, as plain BMP or compressed WebP (Settings' "Compress
 * thumbnails"). The two are kept side by side (AutorTodo, 2026-11-28: "as
 * thumbs comprimidas e raw devem ser preservadas, não uma substituir a
 * outra"): making one never removes the other, and switching the option
 * reads the format it asks for first, the other's while it lacks one.
 */
namespace owl::media::thumbs::thumbpages {
/**
 * The KTX2 pages' sides step (the ASTC thumbnails plan, 2026-12-18): a
 * request is rounded up to a multiple of it, so lists ask few sizes.
 */
inline constexpr int kStep = 64;
/** The largest side a page is made at. */
inline constexpr int kMax = 2048;

/** The KTX2 page of key in dir: `<key>.ktx2`, one per source. */
QString path(const QString& dir, const QString& key);
/** The KTX2 page of key in dir when there is one, else empty. */
QString find(const QString& dir, const QString& key);
/**
 * The longer side of a KTX2 page's base level, read from its header; none
 * when bytes are no KTX2.
 */
std::optional<int> base(const QByteArray& bytes);
/**
 * The side a page has to be made at for a request of requested pixels,
 * when the page there (have; 0 for none) is too small; none when it does.
 * The side is requested rounded up to kStep, between kStep and kMax, and
 * never above source's longer side (nothing is enlarged); an unknown
 * source caps nothing. A smaller request than have keeps the page, so the
 * base only grows (the largest side ever asked).
 */
std::optional<int> pageSide(int requested, int have, QSize source);
/**
 * Removes an old folder's pages (`.bmp`, `.webp`, `.part`), then the folder
 * once empty; returns how many pages went. Disk work: never on the GUI
 * thread.
 */
int removeOld(const QString& dir);

/**
 * Moves the pages' folder from to to, whole: one rename, whatever it holds.
 * False when there was nothing to move, to is there already, or it couldn't.
 */
bool moveFolder(const QString& from, const QString& to);

/** Why load() gave no texture. */
enum class Miss : std::uint8_t {
  kNone,     /**< No page yet: make one. */
  kTooSmall, /**< The page is smaller than asked and the picture has more:
                  make it again at pageSide() (the old one stays meanwhile). */
  kBroken,   /**< Unreadable (a write cut short, a full disk): removed. */
};
/**
 * key's page in dir as the GPU levels for side pixels (the smallest level
 * covering it, down to 1x1), in gpu's format; source is the picture's own
 * size (an empty one caps nothing). Disk work: a reader thread.
 */
std::expected<owl::texture::KtxTex, Miss> load(const QString& dir,
                                               const QString& key, int side,
                                               QSize source,
                                               owl::texture::Gpu gpu);
/** Who encodes a page. */
enum class Encoder {
  kCpu, /**< KTX2 UASTC with RDO and zstd: seconds to a minute a page. */
  /**
   * ASTC 4x4 by the GPU's compute shader (GpuAstc, 2026-12-20: "usar as
   * threads da gpu com o opengl para o transcode"), zstd on the CPU:
   * milliseconds, for a GPU that samples ASTC.
   */
  kGpu,
  /**
   * ASTC 4x4 by astcenc at its fastest, on the calling thread alone: tens to
   * hundreds of milliseconds, for many pages at once, one a core (ThumbCache).
   */
  kThisCore,
  /**
   * kThisCore in ASTC 8x8: a quarter to a third of 4x4 on the disk and a
   * quarter on the GPU, for a little sharpness (Preferences::compressThumbs;
   * the user, 2026-12-24: "comprime bastante … mas com pouca perda de
   * qualidade", then "Comprime mais o ktx": 6x6 for a day, twice the size).
   */
  kSmall,
};
/**
 * image as key's page in dir (KTX2, its whole pyramid, by encoder),
 * through a .part file; the bytes written, or why not. Slow on the CPU: a
 * low-priority thread, never the GUI's.
 */
std::expected<qint64, QString> keep(const QString& dir, const QString& key,
                                    const QImage& image,
                                    Encoder encoder = Encoder::kCpu);
/**
 * texture's first level as a picture (premultiplied RGBA); null for ASTC,
 * which has no pixels for the CPU.
 */
QImage toImage(const owl::texture::KtxTex& texture);

/** The page of key at level in dir. That is `<key>-<level>.webp` or `.bmp`. */
QString path(const QString& dir, const QString& key, int level, bool webp);
/**
 * The page there in the format asked for first, else in the other; empty
 * when there is none.
 */
QString find(const QString& dir, const QString& key, int level,
             bool prefer_webp);
/**
 * bytes as the page at path, through a .part file so a write cut short
 * never leaves half a page; the page in the other format stays.
 */
bool write(const QString& path, const QByteArray& bytes);

/**
 * Removes the pages (`.ktx2`, `.bmp`, `.webp`) and cut writes (`.part`) in dir
 * last changed before cutoff, and returns how many went. A page made after it,
 * and any other file, stays. Disk work: never on the GUI thread.
 */
int removeBefore(const QString& dir, const QDateTime& cutoff);

}  // namespace owl::media::thumbs::thumbpages

#endif  // THUMBPAGES_H
