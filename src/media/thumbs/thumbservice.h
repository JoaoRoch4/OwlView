// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBSERVICE_H
#define THUMBSERVICE_H

#include <owl/async/worker.h>
#include <qqmlregistration.h>

#include <QHash>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QQuickAsyncImageProvider>
#include <QQuickImageResponse>
#include <QSet>
#include <QSize>
#include <QString>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QWaitCondition>
#include <algorithm>
#include <array>
#include <atomic>
#include <deque>
#include <memory>

#include "statefile.h"
#include "thumbqueue.h"

namespace owl::media::thumbs {

class ThumbResponse;

/**
 * The app's thumbnails as a virtual texture (the user's idea, 2026-10-18; the
 * Image Board Helper's thumbnail care): one service for the playlist, the
 * file browser and the downloads, in place of a Thumbnailer each.
 *
 * - Page table: what is known of each source, its shape, length and whether
 *   it has a picture at all, kept in memory and in the app's cache
 *   (thumbs/v3/facts.json, StateFile), so lists lay their frames out at the
 *   right shape before any picture is made. Filled in the background, at low
 *   priority, from the metadata only (want()).
 * - Pages: each picture made once, at 640, 256 and 128 pixels a side, in
 *   the app's cache (`thumbs/v4/<sha1>-<side>.bmp`, or `.webp`), which
 *   Android's "Clear cache" empties: plain BMP, or compressed WebP
 *   (libwebp) with Preferences::compressThumbs (setCompress), kept side
 *   by side (thumbpages, 2026-11-28): making one never removes the other,
 *   and the option's format is read first, the other's while it lacks one. A
 *   new version of the layout is a new folder; the old ones go in a sweep.
 * - Residency: QML asks for `image://thumb/<source>` at the size it shows
 *   (sourceSize, quantized to the levels): only what is on screen loads, at
 *   the level that fits. A page on the disk is read by two threads; a missing
 *   one is made on one of two decoding threads (the second only takes what
 *   needs no video decoder: pictures and pages), the frames on screen first, top
 *   to bottom (raise(); ThumbQueue), and a request whose frame scrolled away
 *   is dropped before it starts (QQuickImageResponse::cancel).
 * - Decoders: one at a time, as the phone has few (the IBH keeps one for the
 *   player); the scene and seek previews borrow it (borrowDecoder).
 */
class ThumbService : public QObject {
  Q_OBJECT

 public:
  struct Facts {
    double aspect = 0;       /**< Width / height as shown; 0 while unknown. */
    qint64 duration_ms = -1; /**< -1 while unknown; 0 for a picture. */
    bool no_picture = false; /**< Tried: nothing to show (the icon stays). */
    qint64 tried = 0; /**< When no picture or no facts came (s since 1970). */
    /**
     * A video's size as shown and average frame rate (0 while unknown), for
     * whether the hardware decoder takes it (ReduceManager::knownHeavy).
     */
    int width = 0;
    int height = 0;
    double fps = 0;
  };

  explicit ThumbService(QObject* parent = nullptr);
  ~ThumbService() override;
  ThumbService(const ThumbService&) = delete;
  ThumbService& operator=(const ThumbService&) = delete;

  /**
   * The one made by main(); null before.
   * The pages' sides (the longer one), one per drawer view: 640 for
   * Masonry's frames (about 600 px across), 256 for a Double row's (about
   * 294 px), 128 for a List line's (64 dp). Until 2026-10-24 the smaller
   * two were 320 and 160; the user found them too heavy to scroll (decoding
   * and uploading 56% more pixels per frame).
   */
  static constexpr std::array kLevels{128, 256, 640};
  static constexpr int kTop = kLevels.back();
  /**
   * The smallest level that covers pixels (a frame's longer side, in device
   * pixels); the top one when unknown (0) or larger. So QML's pixmap cache
   * keeps one picture per level, not one per frame width.
   */
  static constexpr int levelFor(int pixels) {
    if (pixels <= 0) return kTop;
    const auto level = std::ranges::find_if(
        kLevels, [pixels](int side) { return pixels <= side; });
    return level != kLevels.end() ? *level : kTop;
  }

  static ThumbService* instance();
  /**
   * What QML shows for source; nothing for a page whose picture yt-dlp
   * hasn't named yet (setRemoteImage), so its frame loads once it has. The
   * URL is `image://thumb/<source, base64url>`.
   */
  static QUrl imageUrl(const QUrl& source);
  /**
   * The source an image://thumb/ address or provider id names (the
   * generation after it left out).
   */
  static QUrl sourceOfId(const QString& id);

  /**
   * image's frame came on screen with no picture: made before the frames
   * off it (a list's buffer), after those that came on screen before it.
   */
  void raise(const QUrl& image);
  /** image's frame left the screen: back among the others. */
  void lower(const QUrl& image);

  /** The page table: what is known of source (no disk, no decoding). */
  Facts facts(const QUrl& source) const;
  /**
   * The largest picture made of source (a BMP or WebP file), or empty when
   * none is
   * made yet: what the media notification shows (the user's request of
   * 2026-11-18). Told through factsChanged once one is made.
   */
  QString picturePath(const QUrl& source) const;
  /** Their shapes and lengths, learnt in the background (low priority). */
  void want(const QList<QUrl>& sources);
  /**
   * A link's page names its picture (yt-dlp's "thumbnail"): fetched when the
   * link's frame is shown. Told through factsChanged.
   */
  void setRemoteImage(const QUrl& page, const QUrl& image);
  /**
   * source is another file now (a copy took its name): what was known of it
   * and its pages go, to be learnt again.
   */
  void forget(const QUrl& source);
  /**
   * New pages as compressed WebP (true) or plain BMP (false, the default):
   * WebP took about 2 s a thumbnail in a Debug build (2026-11-18), with
   * libwebp unoptimized, and held the decoding thread meanwhile. Any thread.
   */
  void setCompress(bool compress) { compress_ = compress; }
  bool compress() const { return compress_; }
  /**
   * Settings' "Redo thumbnails": every page goes, to be made again as it is
   * next shown; a source found with no picture is tried again at once; and
   * imageUrl() names a new generation, so QML's image cache doesn't hand an
   * old picture back to a list that asks again.
   */
  void redoAll();
  /**
   * A preview takes the decoder: no thumbnail starts until it is given back.
   */
  void borrowDecoder();
  void returnDecoder();

  /**
   * The decoding thread's queue now: what the log's "thumbs:" line says,
   * and the debug bridge's /debug/state.
   */
  struct QueueState {
    int waiting = 0;  /**< Pictures asked for and not made yet. */
    int onScreen = 0; /**< Of them, frames on screen (raised). */
    int probes = 0;   /**< Facts to learn in the background. */
    int decoderLent = 0;
    int answersOpen = 0; /**< QML's requests not answered yet. */
    /** The key being made; empty: idle. A probe's is `probe <key>`. */
    QString making;
    qint64 makingForMs = 0;
  };
  QueueState queueState() const;

  /** The provider's side: a response for source at the requested size. */
  ThumbResponse* respond(const std::shared_ptr<ThumbService>& self,
                         const QUrl& source, const QSize& requested);
  /** A response no longer wanted (its frame scrolled away). */
  void cancel(ThumbResponse* response);

 signals:
  /** New facts for these sources, a fifth of a second's worth at a time. */
  void factsChanged(const QList<QUrl>& sources);

 private:
  struct Job {
    QUrl source;
    QString key;
    QList<ThumbResponse*> waiting; /**< Each gets the level it asked for. */
    bool started = false;
  };

  /**
   * Which decoding thread: kAll makes anything, in order_'s order;
   * kNoDecoder (the second one, the user, 2026-12-15: "seria bom inserir
   * mais uma thread para servir as thumbs") only what needs no video
   * decoder (pictures and pages), so the one decoder stays one.
   */
  enum class Lane { kAll, kNoDecoder };
  static constexpr int kLanes = 2;
  void run(Lane lane); /**< A decoding thread. */
  /** mutex_: the next job lane may take, out of jobs_; null for none. */
  std::shared_ptr<Job> takeJob(Lane lane);
  /** mutex_: whether lane has anything to do now. */
  bool hasWork(Lane lane) const;
  /**
   * Makes source's pages (or only learns its facts, probe); returns the 640
   * picture, null for none.
   */
  QImage make(const QUrl& source, const QString& key, bool probe);
  void noteFacts(const QUrl& source, const QString& key, const Facts& facts);
  void tell(const QUrl& source); /**< Any thread: into the next factsChanged. */
  bool hasRemoteImage(const QUrl& page) const;
  void sweep();
  /**
   * The decoding thread's state in the log when it changes (watch_timer_):
   * what waits, the decoder lent, what is being made and for how long, the
   * answers QML still waits for (2026-11-18: the thread stood still with
   * frames waiting, and nothing told why).
   */
  void watch();
  /**
   * facts_file_'s snapshot: a copy under the lock, the JSON made later on
   * the writing thread.
   */
  owl::core::StateFile::Serializer snapshotFacts();

  static std::atomic<ThumbService*> instance_;
  static std::atomic<int> generation_; /**< redoAll()'s count, in imageUrl(). */

  mutable QMutex mutex_; /**< Guards what follows, shared with the threads. */
  QWaitCondition wake_;
  QHash<QString, Facts> facts_;    /**< By key (the source's SHA-1). */
  QHash<QString, QString> remote_; /**< A page's picture URL, by key. */
  QHash<QString, qint64> used_;    /**< When each key was last wanted (s). */
  QHash<QString, std::shared_ptr<Job>> jobs_; /**< By key. */
  ThumbQueue order_;        /**< jobs_' keys, in the order they are made. */
  std::deque<QUrl> probes_; /**< Oldest first, after the jobs. */
  QSet<QString> probing_;   /**< The probes' keys. */
  int borrowed_ = 0;
  bool quit_ = false;
  std::atomic<bool> compress_{true}; /**< Read by the threads, unlocked. */

  std::array<QThread*, kLanes> threads_{}; /**< One per Lane. */
  QThreadPool readers_; /**< Pages already on the disk. */
  owl::core::StateFile facts_file_;
  QList<QUrl> changed_; /**< GUI thread: sources whose facts came. */
  QTimer changed_timer_;
  /** mutex_: the key each lane is making ("" when none). */
  std::array<QString, kLanes> making_;
  /** mutex_: since when (ms since 1970). */
  std::array<qint64, kLanes> making_since_{};
  QTimer watch_timer_;
  QString watched_; /**< GUI thread: watch()'s last line. */
  /**
   * The disk work the GUI thread must not do (redoAll()'s removals).
   * Last: destroyed first, it joins before what its tasks touch goes.
   */
  owl::async::Worker disk_;
};

/**
 * One image request of QML's: finished once, from any thread, with the
 * picture or an error (no picture: QML shows its icon).
 */
class ThumbResponse : public QQuickImageResponse {
 public:
  ThumbResponse(std::shared_ptr<ThumbService> service, int level)
      : service_(std::move(service)), level_(level) {
    ++open_;
  }
  ~ThumbResponse() override {
    if (!finished_) --open_;
  }
  ThumbResponse(const ThumbResponse&) = delete;
  ThumbResponse& operator=(const ThumbResponse&) = delete;
  /** Responses made and not finished yet (ThumbService::watch()). */
  static int openCount() { return open_; }

  QQuickTextureFactory* textureFactory() const override;
  QString errorString() const override { return error_; }
  void cancel() override { service_->cancel(this); }

  int level() const { return level_; }
  /** The first call wins; later ones do nothing. */
  void finish(const QImage& image, const QString& error = QString());

 private:
  std::shared_ptr<ThumbService> service_; /**< Lives while a response does. */
  int level_;
  QImage image_;
  QString error_;
  std::atomic<bool> finished_ = false;
  static inline std::atomic<int> open_ = 0;
};

/**
 * Hands QML's thumbnail requests to the service. They come as
 * `image://thumb/<source>`.
 */
class ThumbProvider : public QQuickAsyncImageProvider {
 public:
  explicit ThumbProvider(std::shared_ptr<ThumbService> service)
      : service_(std::move(service)) {}

  QQuickImageResponse* requestImageResponse(
      const QString& id, const QSize& requested_size) override;

 private:
  std::shared_ptr<ThumbService> service_;
};

static_assert(std::ranges::is_sorted(ThumbService::kLevels));
static_assert(ThumbService::levelFor(64) == 128);
static_assert(ThumbService::levelFor(128) == 128);
static_assert(ThumbService::levelFor(129) == 256);
static_assert(ThumbService::levelFor(600) == 640);
static_assert(ThumbService::levelFor(4000) == 640);
static_assert(ThumbService::levelFor(0) == 640);

/**
 * ThumbService's levels for QML: ThumbLevel.forPixels(side *
 * Screen.devicePixelRatio) for an Image's sourceSize.
 */
class ThumbLevel : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  Q_INVOKABLE static int forPixels(double pixels) {
    return ThumbService::levelFor(static_cast<int>(pixels));
  }
  /** ThumbService::redoAll(), for the settings panel. */
  Q_INVOKABLE static void redoAll();
  /**
   * ThumbService::raise() and lower(), for a frame (SceneThumbnail) whose
   * picture is loading: image is its image://thumb/ address.
   */
  Q_INVOKABLE static void raise(const QUrl& image);
  Q_INVOKABLE static void lower(const QUrl& image);
};

}  // namespace owl::media::thumbs

#endif  // THUMBSERVICE_H
