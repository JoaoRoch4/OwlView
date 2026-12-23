// SPDX-License-Identifier: BSD-3-Clause

#ifndef REDUCEMANAGER_H
#define REDUCEMANAGER_H

#include <owl/external/qt/async/thread.h>
#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QModelIndex>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QThread>
#include <QUrl>
#include <QVariant>
#include <QWaitCondition>
#include <functional>
#include <memory>
#include <stop_token>

#include "addresses.h"
#include "playersession.h"
#include "progressnotification.h"
#include "statefile.h"
#include "threadsafety.h"

namespace owl::jobs {

/**
 * The drawer's Conversions tab (the user's request, 2026-10-18): videos the
 * phone can't play smoothly (vreduce::fits: past 2560 × 1088, or past
 * 2560x1080 at 60 fps; until 2026-11-16 past 1920 × 1088 or 1080p60) turned
 * into a
 * 1080p H.264 MP4 of up to 60 fps, by VideoReducer's engine (src/reduce/,
 * Android only) with the phone's hardware encoder. Asked for when such a
 * video opens (PlayerSession::heavyVideoOpened) or from the item menu. Where
 * the copy goes is asked each time: beside the original ("name [1080p].mp4"),
 * in place of it (the original to Android's trash), or in Movies/Reduzidos.
 * The copies kept apart are remembered, and opening the original plays its
 * copy. One conversion at a time, on a thread of its own, about 0.6× real
 * time; a foreground service (ReduceService.kt) keeps the app alive, with
 * the progress in a notification. The list, the copies and the videos the
 * user chose to play as they are go to reductions.json.
 */
class ReduceManager : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  /** Moves and reloads what plays when a copy is ready. */
  Q_PROPERTY(owl::media::playback::PlayerSession* session READ session WRITE
                 setSession NOTIFY sessionChanged FINAL)
  /** The conversions waiting or in progress. */
  Q_PROPERTY(int active READ active NOTIFY countsChanged FINAL)
  /** Whether any is over (done, failed or cancelled), to clear. */
  Q_PROPERTY(bool hasFinished READ hasFinished NOTIFY countsChanged FINAL)
  /** Android only: MediaCodec's encoder. */
  Q_PROPERTY(bool available READ available CONSTANT FINAL)
  /** The own folder's name for the user ("Movies/Reduzidos"). */
  Q_PROPERTY(QString folderName READ folderName CONSTANT FINAL)

 public:
  enum Role {
    kTitleRole = Qt::UserRole + 1,
    kStatusRole,   /**< Status. */
    kProgressRole, /**< 0 to 1; -1 while unknown. */
    kDetailRole,   /**< Under the title: the plan, the progress, the error… */
    kSourceRole,   /**< The original. */
    kOutputRole,   /**< The copy, once done. */
    /**
     * For the frame (ThumbService): the copy's picture once done, else the
     * original's; its shape and length.
     */
    kThumbnailRole,
    kAspectRole,
    kDurationRole,
  };

  /** Not kQueued: QML only reaches enum values that start with a capital. */
  enum Status { Queued, Running, Done, Failed, Cancelled };
  Q_ENUM(Status)
  enum Destination { Beside, Replace, OwnFolder };
  Q_ENUM(Destination)

  explicit ReduceManager(QObject* parent = nullptr);
  ~ReduceManager() override;

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  owl::media::playback::PlayerSession* session() const { return session_; }
  void setSession(owl::media::playback::PlayerSession* session);
  int active() const;
  bool hasFinished() const;
  static bool available();
  QString folderName() const;

  /** Queues source (a local file or content:// URI) for destination. */
  Q_INVOKABLE void reduce(const QUrl& source,
                          owl::jobs::ReduceManager::Destination destination);
  /** The user plays source as it is: not asked again. */
  Q_INVOKABLE void decline(const QUrl& source);
  /** Stops a conversion waiting or in progress; its partial file goes. */
  Q_INVOKABLE void cancel(int row);
  /** Takes a conversion off the list, cancelled first; a copy stays. */
  Q_INVOKABLE void remove(int row);
  Q_INVOKABLE void clearFinished();

  /**
   * The copy that plays in source's place (kept apart, still there), or an
   * empty URL.
   */
  QUrl copyOf(const QUrl& source) const;
  /**
   * Whether to offer a conversion when source, too heavy for the decoder,
   * opens: not declined, not queued, no copy, and the settings offer copies
   * (Preferences::offerReduce).
   */
  bool shouldAsk(const QUrl& source) const;
  /**
   * For the item menu (README §11: heavy videos only): a local video whose
   * size and rate ThumbService measured past the decoder. One not measured
   * yet gets no item: the lists ask ThumbService for it as they show it.
   */
  static bool knownHeavy(const QUrl& source);
  /**
   * Whether the copy can go beside source or replace it: a local file. A
   * content:// URI has no folder to write in, only the own folder.
   */
  Q_INVOKABLE static bool canPlaceBeside(const QUrl& source);
  /**
   * The destinations the prompt offers for source: the one picked in the
   * settings when it can be done for it (Preferences::reduceDestination),
   * else all that can (only OwnFolder for a content:// file).
   */
  Q_INVOKABLE static QList<int> choicesFor(const QUrl& source);
  /**
   * A video just saved (a download): heavyFileFound once ThumbService has
   * measured it, if it is past the hardware decoder and shouldAsk.
   */
  Q_INVOKABLE void offerIfHeavy(const QUrl& source);
  /**
   * A video downloaded to be converted (⚡ 1080p): queued for the own folder,
   * without asking, once ThumbService has measured it past the hardware
   * decoder; a video that fits is left as it is.
   */
  Q_INVOKABLE void reduceIfHeavy(const QUrl& source);
  /** "3840 × 2160, 60 fps", for the prompt. */
  static QString summary(int width, int height, double fps);

  /**
   * Where a video handed to reduceIfHeavy stands, for Image Board Helper's
   * server (ScriptBridge): still to be measured, within the decoder (no
   * conversion), or its conversion's status and progress. A heavy one with
   * no conversion listed (none possible here, unreadable, or taken off the
   * list) reads Failed; one whose copy exists, Done.
   */
  struct Conversion {
    enum Stage { kMeasuring, kFits, kConverting };
    Stage stage = kMeasuring;
    Status status = Queued; /**< kConverting's. */
    double progress = -1;   /**< kConverting's: 0 to 1; -1 while unknown. */
  };
  Conversion conversionOf(const QUrl& source) const;

 signals:
  void sessionChanged();
  void countsChanged();
  /** An offerIfHeavy video past the decoder; summary as summary() words it. */
  void heavyFileFound(const QUrl& source, const QString& summary);
  /** A conversion ended with its copy, or without one (UiSounds). */
  void converted();
  void lost();

 private:
  struct Entry {
    int id = 0;
    QUrl source;
    QString title;
    Destination destination = Beside;
    Status status = Queued;
    double progress = -1;
    QString detail;
    QUrl output;
    /**
     * The engine found it within the decoder: Failed, "nothing to do"
     * (conversionOf says kFits).
     */
    bool fits = false;
  };
  struct Job {
    int id = 0;
    QUrl source;
    Destination destination = Beside;
  };
  struct Outcome {
    QString part;  /**< The copy written, still named .part. */
    QString error; /**< Empty when it worked. */
    QString plan;  /**< "3840 × 2160, 60 fps → 1920 × 1080". */
    bool cancelled = false;
    bool fits = false; /**< The decoder takes it as it is. */
  };

  void run(); /**< The conversion thread. */
  Outcome convert(const Job& job, const std::stop_token& stop);
  /**
   * Applies change to conversion id's entry on the GUI thread, from any
   * thread; nothing once it is cancelled or off the list.
   */
  void post(int id, std::function<void(Entry&)> change);
  void finish(int id, const Outcome& outcome);
  /**
   * Moves the finished .part to where entry wants it; the copy's path, or
   * an empty string (error set).
   */
  QString place(Entry& entry, const QString& part, QString& error);
  /** Where a conversion writes its copy until it is done. */
  static QString partOf(const QUrl& source, Destination destination);
  int rowOf(int id) const;
  void enqueue(const Entry& entry);
  void save();
  void load();
  void updateService();
  static QUrl pictureOf(const Entry& entry);
  void factsChanged(const QList<QUrl>& sources);
  /** offerIfHeavy's and reduceIfHeavy's start. */
  void watchHeavy(const QUrl& source, bool automatic);
  /**
   * An offerIfHeavy or reduceIfHeavy source: true once decided (measured, or
   * no facts).
   */
  bool checkHeavy(const QUrl& source);

  QPointer<owl::media::playback::PlayerSession> session_;
  QList<Entry> entries_;
  /** offerIfHeavy's sources still waiting for ThumbService's facts. */
  QSet<QUrl> heavy_pending_;
  /** Those of them from reduceIfHeavy: converted without asking. */
  QSet<QUrl> heavy_automatic_;
  int next_id_ = 1;
  QHash<QString, QString> copies_; /**< Original's URL → copy's path. */
  QSet<QString> declined_;         /**< Originals' URLs. */
  /** reductions.json (after what it saves: its last write reads them). */
  owl::core::StateFile file_;
  /** ReduceService.kt's, with the progress. */
  owl::android::notify::ProgressNotification service_{
      OWL_JNI_CLASS("ReduceService"), "conversion notification"};

  std::unique_ptr<owl::async::thread<QThread>> thread_;
  owl::core::Mutex mutex_{
      "the conversions"}; /**< Guards what follows, shared with the thread. */
  QWaitCondition wake_;
  QList<Job> queue_;
  int running_ = 0; /**< The job in progress' id; 0 for none. */
  std::unique_ptr<std::stop_source> stop_; /**< The running job's. */
  bool quit_ = false;
};

}  // namespace owl::jobs

#endif  // REDUCEMANAGER_H
