// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBSERVICE_H
#define THUMBSERVICE_H

#include <owl/async/worker.h>
#include <owl/external/qt/async/thread.h>
#include <owl/texture/texture.h>
#include <qqmlregistration.h>

#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QList>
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
#include <chrono>
#include <deque>
#include <expected>
#include <memory>
#include <optional>

#include "aheadplan.h"
#include "notificationart.h"
#include "statefile.h"
#include "threadsafety.h"
#include "thumbpages.h"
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
 * - Pages: one KTX2 file a source (`thumbs/v5/<sha1>.ktx2`, out of the
 *   cache, the ASTC
 *   thumbnails plan, 2026-12-18), UASTC with RDO and zstd, its whole
 *   pyramid, at the largest side asked so far (never above the picture's
 *   own), in the app's cache, which Android's "Clear cache" empties. Read
 *   at the side asked and sent to the GPU in ASTC 4x4
 *   (CompressedTextureFactory, by the vkl's vkg) where it samples it, else
 *   in RGBA. A missing or too small page is decoded at the side asked,
 *   shown at once, and encoded on a low-priority thread. A new version of
 *   the layout is a new folder; the old ones go in a sweep.
 * - Residency: QML asks for `image://thumb/<source>` at the size it shows
 *   (sourceSize, quantized to the levels): only what is on screen loads, at
 *   the level that fits. A page on the disk is read by two threads; a missing
 *   one is made on one of two decoding threads (the second only takes what
 *   needs no video decoder: pictures and pages), the frames on screen first,
 * top to bottom (raise(); ThumbQueue), and a request whose frame scrolled away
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
    /** redoAll() came since: read again when next wanted, as they stay. */
    bool stale = false;
  };

  explicit ThumbService(QObject* parent = nullptr);
  ~ThumbService() override;
  ThumbService(const ThumbService&) = delete;
  ThumbService& operator=(const ThumbService&) = delete;

  /** A request with no size: Masonry's frames, about 600 px across. */
  static constexpr int kDefault = 640;
  /**
   * The side a frame asks (its longer side in device pixels) rounded up to
   * a multiple of 64, between 64 and 2048 (the ASTC thumbnails plan,
   * 2026-12-18): the frame's native resolution, in few enough sizes that
   * QML's pixmap cache stays small. kDefault when unknown (0).
   */
  static constexpr int levelFor(int pixels) {
    if (pixels <= 0) return kDefault;
    return std::clamp((pixels + thumbpages::kStep - 1) / thumbpages::kStep *
                          thumbpages::kStep,
                      thumbpages::kStep, thumbpages::kMax);
  }

  /** The one made by main(); null before. */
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
   * source's picture as PNG bytes, made in memory from its page (the user,
   * 2026-12-20: "Converte o ktx pra png na memoria"), or empty when none is
   * made yet: what the media notification shows (the user's request of
   * 2026-11-18). Only the last one asked is kept ("só na ram as que estão
   * sendo exibidas"). Never waits: empty too while it is being made, and
   * pictureMade tells when it is. Told through factsChanged once a page is
   * made.
   */
  QByteArray pictureBytes(const QUrl& source);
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
   * New pages small, in ASTC 8x8 by the CPU (true, the default), or in 4x4,
   * by the GPU where there is one (thumbpages::Encoder). The pages there are
   * stay as they were made. Any thread.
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
  /**
   * The gallery's sources, in its order: while nothing else is wanted, their
   * pictures are made before a frame asks (AheadPlan). GUI thread.
   */
  void setGallery(const QList<QUrl>& sources);
  /**
   * The gallery's sources that have no page yet and may have a picture, in
   * its order (ThumbCache). Lists the pages' folder: not on the GUI thread.
   */
  QList<QUrl> withoutPage() const;
  /** What makePage() came to. */
  enum class PageMade {
    kMade,
    kNoPicture, /**< Nothing to show in it, or it wasn't written. */
    kFull,      /**< The pages' own budget is spent. */
    kNoStorage, /**< The phone has too little storage left. */
  };
  /**
   * source's page, from the file to the disk, on the calling thread
   * (ThumbCache calls it on every core at once): no video decoder but where
   * the CPU can't, and the GPU, for one page at a time, only when it encodes
   * them (setCompress()) and the app is on screen. Meanwhile nothing is made
   * ahead, and a frame asking for the same picture waits for it.
   */
  PageMade makePage(const QUrl& source);
  /** Whether the player plays: nothing is made ahead meanwhile. */
  void setPlaying(bool playing);

  /** A response no longer wanted (its frame scrolled away). */
  void cancel(ThumbResponse* response);

 signals:
  /** New facts for these sources, a fifth of a second's worth at a time. */
  void factsChanged(const QList<QUrl>& sources);
  /** pictureBytes() has source's picture now. */
  void pictureMade(const QUrl& source);

 private:
  struct Job {
    QUrl source;
    QString key;
    QList<ThumbResponse*> waiting; /**< Each gets the level it asked for. */
    int side = 0;                  /**< The largest side asked: what is made. */
    bool started = false;
  };
  /** A picture made, waiting for its page to be written (encodeLoop()). */
  struct Encode {
    QUrl source; /**< Told once its page is written (the notification). */
    QString key;
    QImage picture;
    bool ahead = false; /**< No frame asked for it (makeAhead()). */
  };
  /** Pages waiting to be written at most; past it the oldest is dropped. */
  static constexpr std::size_t kMaxEncodes = 32;

  /**
   * Which decoding thread: kAll makes anything, in order_'s order;
   * kNoDecoder (the second one, the user, 2026-12-15: "seria bom inserir
   * mais uma thread para servir as thumbs") only what needs no video
   * decoder (pictures and pages), so the one decoder stays one; kAhead (the
   * third, 2026-12-22: "cria mais threads") the same, and the pictures made
   * ahead. The videos made ahead are kAll's; kNoDecoder makes none, so one
   * thread is always there for the screen.
   */
  using Lane = owl::media::thumbs::Lane;
  static constexpr int kLanes = 3;
  void run(Lane lane); /**< A decoding thread. */
  /** mutex_: the next job lane may take, out of jobs_; null for none. */
  std::shared_ptr<Job> takeJob(Lane lane);
  /** mutex_: whether lane may make job now: no other lane is making it. */
  bool mayTake(Lane lane, const Job& job) const;
  /** mutex_: whether lane has anything to do now. The probes are kAll's. */
  bool hasWork(Lane lane) const;
  /** What make() is for. */
  enum class Purpose {
    kProbe, /**< Only its facts. */
    kFrame, /**< A frame that asked. */
    kAhead, /**< No frame yet (makeAhead()). */
    kPage,  /**< makePage(), which writes the page itself. */
  };
  /**
   * Makes source's picture at side (or only learns its facts, kProbe), and
   * queues its page, but for kPage; returns the picture, null for none.
   */
  QImage make(const QUrl& source, const QString& key, Purpose purpose,
              int side);
  /** job's responses get top (null: no picture). */
  void answer(Job& job, const QImage& top);
  /** mutex_: aheadWait() for lane, as things are. */
  std::optional<std::chrono::milliseconds> aheadPause(Lane lane) const;
  /** mutex_: the next source lane makes ahead; empty when none is left. */
  QUrl takeAhead(Lane lane);
  /** source's page before a frame asks, unless it has one. */
  void makeAhead(const QUrl& source, const QString& key);
  /** Whether the phone's power allows it now; if not, when to ask again. */
  bool powerAllowsAhead();
  /** GUI thread: the app came on screen or left it. */
  void setOnScreen(bool on_screen);
  /** mutex_: a frame asked for source at level (the ones ahead follow it). */
  void noteAsked(const QUrl& source, const QString& key, int level);
  /** mutex_: the level a frame would ask key's picture at; 0: unknown. */
  int sideAhead(const QString& key) const;
  /** mutex_: picture as key's page, after what waits (the oldest dropped). */
  void queueEncode(const QUrl& source, const QString& key,
                   const QImage& picture, bool ahead);
  /**
   * The low-priority threads writing the pages. Two where the GPU encodes
   * (one at a time there): one page is compressed and written while the
   * other's blocks are made. The CPU's encoder has threads of its own.
   */
  static constexpr int kEncoders = 2;
  void encodeLoop(std::size_t at);
  /** makePage()'s picture to the disk, by the encoder free for it. */
  std::expected<qint64, QString> encodePage(const QString& key,
                                            const QImage& picture);
  /** page to the disk; its bytes, or none when it couldn't. */
  std::optional<qint64> writePage(const Encode& page);
  /**
   * mutex_: the page thread at writes next, a frame's before one made ahead;
   * never one being written. end(): none.
   */
  std::deque<Encode>::iterator nextEncode(std::size_t at);
  /** mutex_: the size pageSide() caps at for key; empty when unknown. */
  QSize sourceSize(const QString& key) const;
  /** A reader thread: key's page for response, or the picture made. */
  void serve(const QUrl& source, const QString& key, ThumbResponse* response);
  /** response joins source's job (made on a decoding thread). */
  void enqueue(const QUrl& source, const QString& key, ThumbResponse* response);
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
   * facts_file_'s snapshot: shared copies under the lock; what is kept is
   * picked and turned into bytes later, on the writing thread.
   */
  owl::core::StateFile::Serializer snapshotFacts();

  static std::atomic<ThumbService*> instance_;
  static std::atomic<int> generation_; /**< redoAll()'s count, in imageUrl(). */

  mutable owl::core::Mutex mutex_{
      "the thumbnails"}; /**< Guards what follows, shared with the threads. */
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

  std::array<std::unique_ptr<owl::async::thread<QThread>>, kLanes>
      threads_;                /**< One per Lane. */
  std::deque<Encode> encodes_; /**< mutex_: the pages to write, in order. */
  QWaitCondition encode_wake_;
  std::array<std::unique_ptr<owl::async::thread<QThread>>, kEncoders>
      encoders_; /**< encodeLoop(). */
  /** mutex_: the key each of encoders_ is writing ("" when none). */
  std::array<QString, kEncoders> encoding_;
  AheadPlan ahead_;                 /**< mutex_. */
  bool playing_ = false;            /**< mutex_. */
  bool on_screen_ = true;           /**< mutex_: the app is. */
  bool stopped_off_screen_ = false; /**< mutex_: until it comes back. */
  QDeadlineTimer ahead_rest_{0};    /**< mutex_: nothing ahead until then. */
  QElapsedTimer asked_; /**< mutex_: since a frame last asked for a picture. */
  /**
   * mutex_: the largest level a frame asked for, of the pictures wider than
   * tall and of the others: a list's frames share their width, so a tall one
   * asks for more. 0: none yet.
   */
  std::array<int, 2> asked_sides_{};
  /** mutex_: the pages' size on the disk; none until sweep() counts it. */
  std::optional<qint64> pages_bytes_;
  /**
   * The GPU's encoder failed with the app on screen: nothing more is made
   * ahead, and one page is written at a time. This run only.
   */
  std::atomic<bool> gpu_refused_{false};
  /**
   * mutex_: the largest side a source gave when it gave less than asked
   * (cover art, a small remote picture), so its page isn't remade at every
   * load. This run only.
   */
  QHash<QString, int> most_;
  std::unique_ptr<NotificationArt> art_; /**< pictureBytes()'s one picture. */
  QThreadPool readers_;                  /**< Pages already on the disk. */
  owl::core::StateFile facts_file_;
  QList<QUrl> changed_; /**< GUI thread: sources whose facts came. */
  QTimer changed_timer_;
  /** mutex_: the key each lane is making ("" when none). */
  std::array<QString, kLanes> making_;
  std::array<bool, kLanes> making_ahead_{}; /**< mutex_: for no frame. */
  QSet<QString> paging_; /**< mutex_: makePage()'s keys, being made. */
  std::atomic<bool> compress_{true}; /**< Read by the threads, unlocked. */
  std::atomic_flag gpu_paging_;      /**< One of makePage()'s has the GPU. */
  /** makePage()'s one video decoder at a time, where the CPU can't. */
  owl::core::Mutex one_decoder_{"the video decoder, for the cache"};
  /** mutex_: since when (ms since 1970). */
  std::array<qint64, kLanes> making_since_{};
  QTimer watch_timer_;
  QString watched_; /**< GUI thread: watch()'s last line. */
  /**
   * The disk work the GUI thread must not do (redoAll()'s removals).
   * Last: destroyed first, it joins before what its tasks touch goes.
   */
  owl::async::Worker disk_{"thumb disk"};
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
  /** A page read for the GPU: its levels, ASTC or RGBA (a reader thread). */
  void finish(std::shared_ptr<const owl::texture::KtxTex> texture);

 private:
  std::shared_ptr<ThumbService> service_; /**< Lives while a response does. */
  int level_;
  QImage image_;
  std::shared_ptr<const owl::texture::KtxTex> texture_;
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

static_assert(ThumbService::levelFor(1) == 64);
static_assert(ThumbService::levelFor(64) == 64);
static_assert(ThumbService::levelFor(65) == 128);
static_assert(ThumbService::levelFor(600) == 640);
static_assert(ThumbService::levelFor(4000) == 2048);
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
