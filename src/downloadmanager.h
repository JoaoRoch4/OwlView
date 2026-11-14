// SPDX-License-Identifier: BSD-3-Clause

#ifndef DOWNLOADMANAGER_H
#define DOWNLOADMANAGER_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QModelIndex>
#include <QMutex>
#include <QSet>
#include <QSettings>
#include <QString>
#include <QThread>
#include <QUrl>
#include <QVariant>
#include <QWaitCondition>
#include <functional>
#include <optional>

#include "statefile.h"
#include "thumbservice.h"

// The file browser's Downloads tab: page links (YouTube and the other sites
// yt-dlp knows) saved as files in the storage's Download folder, through
// yt-dlp (ytdlp.h), in the quality chosen (HD video and audio joined into an
// MP4 by youtubedl-android's FFmpeg). One download at a time, on a thread of
// its own: playing a link (LinkResolver, on another) never waits for one. A
// list model of the downloads, newest first, with their progress; kept for
// the next run, which takes up those left unfinished. On Android a foreground
// service (DownloadService.java) keeps the app alive meanwhile, with the
// progress in a notification.
class DownloadManager : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  // Where the files go, and its name for the user.
  Q_PROPERTY(QUrl folder READ folder CONSTANT FINAL)
  Q_PROPERTY(QString folderName READ folderName CONSTANT FINAL)
  // The downloads waiting or in progress.
  Q_PROPERTY(int active READ active NOTIFY countsChanged FINAL)
  // Whether any is over (done, failed or cancelled), to clear.
  Q_PROPERTY(bool hasFinished READ hasFinished NOTIFY countsChanged FINAL)
  // For the downloads to come; kept for the next run.
  Q_PROPERTY(
      Quality quality READ quality WRITE setQuality NOTIFY qualityChanged FINAL)

 public:
  enum Role {
    kTitleRole = Qt::UserRole + 1,
    kStatusRole,    // Status.
    kProgressRole,  // 0 to 1; -1 while unknown.
    kDetailRole,    // Under the title: size and speed, the error…
    kFileRole,      // The saved file, once done.
    // For the drawer's frames (ThumbService): the saved file's picture, or
    // until then the page's; its shape (width / height, 0 unknown) and
    // length (ms, -1 unknown).
    kThumbnailRole,
    kAspectRole,
    kDurationRole,
    kExtRole,  // "mp4", "m4a" (the audio alone) until the file is known.
  };

  // Not kQueued: QML only reaches enum values that start with a capital.
  enum Status { Queued, Running, Done, Failed, Cancelled };
  Q_ENUM(Status)
  // The tallest video wanted (H.264 and AAC preferred, which the phone
  // decodes in hardware), or the audio alone.
  enum Quality { Up1080, Up720, Up480, AudioOnly };
  Q_ENUM(Quality)

  explicit DownloadManager(QObject* parent = nullptr);
  ~DownloadManager() override;

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  QUrl folder() const { return QUrl::fromLocalFile(folder_); }
  QString folderName() const;
  int active() const;
  bool hasFinished() const;
  Quality quality() const { return quality_; }
  void setQuality(Quality quality);

  // Queues text if it is an http(s) link; false if it isn't.
  Q_INVOKABLE bool download(const QString& text);
  // The same, and once saved the video is converted to 1080p if it is past
  // the hardware decoder (Image Board Helper's ⚡ 1080p).
  Q_INVOKABLE bool downloadAndReduce(const QString& text);

  // Image Board Helper's server (ScriptBridge): link, downloaded with referer
  // (if not empty) sent as Referer, which the site's fast host wants, listed
  // as title (if not empty) instead of the file's name; reduce as
  // downloadAndReduce. The download's id, or 0 if link isn't http(s).
  int queue(const QUrl& link, const QUrl& referer, const QString& title,
            bool reduce);
  // A download the list still has, by id, for the server.
  struct State {
    Status status = Queued;
    double progress = -1;  // 0 to 1; -1 while unknown.
    QUrl file;             // Once done.
    QString detail;        // The error, once failed.
    bool reduce = false;   // Converted once saved.
  };
  std::optional<State> state(int id) const;
  // Stops a download waiting or in progress; its partial file goes.
  Q_INVOKABLE void cancel(int row);
  // Takes a download off the list, cancelled first; a saved file stays.
  Q_INVOKABLE void remove(int row);
  // The ↺ of one that failed or was cancelled: queued again, the same page,
  // quality and conversion (downloadAndReduce).
  Q_INVOKABLE void retry(int row);
  // Whether row failed or was cancelled (its ↺ and "Try again").
  Q_INVOKABLE bool canRetry(int row) const;
  // The page row downloads, as text (the menu's "Copy link"); empty out of
  // range.
  Q_INVOKABLE QString linkAt(int row) const;
  Q_INVOKABLE void clearFinished();

 signals:
  void countsChanged();
  void qualityChanged();
  // A download finished, saved as file (Main.qml offers a conversion when it
  // is past the hardware decoder, or starts one for reduce).
  void saved(const QUrl& file, bool reduce);
  // A link went into the list (the online list takes it, Main.qml), and
  // later yt-dlp's name for it.
  void linkAdded(const QUrl& page);
  void linkNamed(const QUrl& page, const QString& title);

 private:
  struct Entry {
    int id = 0;
    QUrl page;
    QString title;  // The link's, until yt-dlp names the file.
    Status status = Queued;
    Quality quality = Up1080;
    double progress = -1;
    QString detail;
    QUrl file;
    bool reduce = false;  // Converted once saved (downloadAndReduce).
    QUrl referer;         // Sent as Referer (queue()).
    // The title was given (queue()): yt-dlp's name for the file doesn't
    // replace it.
    bool named = false;
  };
  struct Job {
    int id = 0;
    QUrl page;
    Quality quality = Up1080;
    QUrl referer;
  };
  struct Outcome {
    QString file;   // The saved file's path.
    QString error;  // Empty when it worked.
    bool cancelled = false;
  };

  // Queues entry (its page an http(s) link); its id.
  int add(Entry entry);
  void run();  // The download thread.
  Outcome fetch(const Job& job);
  // Applies change to download id's entry on the GUI thread, from any thread;
  // nothing once it is cancelled or off the list.
  void post(int id, std::function<void(Entry&)> change);
  void finish(int id, const Outcome& outcome);
  int rowOf(int id) const;
  // Hands entry to the download thread.
  void enqueue(const Entry& entry);
  // The list, for the next run.
  void save();
  void load();
  // DownloadService: on while any download is waiting or under way, its
  // notification showing the one under way.
  void updateService();

  // What a download's frame shows: the saved file, or its page until then.
  static QUrl pictureOf(const Entry& entry);
  static ThumbService::Facts factsOf(const Entry& entry);
  // ThumbService learnt the shapes or lengths of sources.
  void factsChanged(const QList<QUrl>& sources);

  QString folder_;
  QList<Entry> entries_;
  int next_id_ = 1;
  Quality quality_ = Up1080;
  QSettings settings_;
  // downloads.json (after entries_: its last write reads them).
  StateFile list_file_;
  bool service_on_ = false;

  QThread* thread_ = nullptr;
  QMutex mutex_;  // Guards what follows, shared with the thread.
  QWaitCondition wake_;
  QList<Job> queue_;
  int running_ = 0;  // The job in progress' id; 0 for none.
  QSet<int> cancelled_;
  bool quit_ = false;
};

#endif  // DOWNLOADMANAGER_H
