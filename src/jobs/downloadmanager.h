// SPDX-License-Identifier: BSD-3-Clause

#ifndef DOWNLOADMANAGER_H
#define DOWNLOADMANAGER_H

#include <owl/async/errand.h>
#include <owl/async/process.h>
#include <owl/external/qt/async/thread.h>
#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QModelIndex>
#include <QSet>
#include <QSettings>
#include <QString>
#include <QThread>
#include <QUrl>
#include <QVariant>
#include <QWaitCondition>
#include <array>
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "addresses.h"
#include "freememory.h"
#include "posttags.h"
#include "priorityrule.h"
#include "progressnotification.h"
#include "sitelimits.h"
#include "statefile.h"
#include "threadsafety.h"
#include "thumbservice.h"

class TestDownloadManager;  // tst_downloadmanager.cpp: pythonOf().

namespace owl::jobs {

/**
 * The file browser's Downloads tab: page links (YouTube and the other sites
 * yt-dlp knows) saved as files in the folders chosen for videos and for
 * pictures (Movies and Pictures of the storage until then), through
 * yt-dlp (ytdlp.h), in the quality chosen (HD video and audio joined into an
 * MP4 by the player's FFmpeg). Up to maxRunning at once, each on a
 * thread of its own: playing a link (LinkResolver, on another) never waits
 * for one. An image board's post is identified first (its file's link, md5
 * and tags), by kMaxIdentifying threads of their own, then downloaded. A
 * list model of the downloads, newest first, with their progress; kept for
 * the next run, which takes up those left unfinished. On Android a foreground
 * service (DownloadService.kt) keeps the app alive meanwhile, with the
 * progress in a notification.
 */
class DownloadManager : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  /**
   * Where videos (and GIFs) and pictures go, and their names for the user:
   * the folders chosen in Settings, else the storage's Movies and Pictures.
   */
  Q_PROPERTY(QString videoFolder READ videoFolder NOTIFY foldersChanged FINAL)
  Q_PROPERTY(
      QString pictureFolder READ pictureFolder NOTIFY foldersChanged FINAL)
  Q_PROPERTY(
      QString videoFolderName READ videoFolderName NOTIFY foldersChanged FINAL)
  Q_PROPERTY(QString pictureFolderName READ pictureFolderName NOTIFY
                 foldersChanged FINAL)
  /** The downloads waiting or in progress. */
  Q_PROPERTY(int active READ active NOTIFY countsChanged FINAL)
  /** The downloads paused: neither waiting nor finished. */
  Q_PROPERTY(int paused READ paused NOTIFY countsChanged FINAL)
  /**
   * How many download at once, kMinRunning to kMaxChoice, kept
   * (downloads/maxRunning): the Downloads tab's and Settings' combo.
   */
  Q_PROPERTY(int maxRunning READ maxRunning WRITE setMaxRunning NOTIFY
                 maxRunningChanged FINAL)
  /** Whether any is over (done, failed or cancelled), to clear. */
  Q_PROPERTY(bool hasFinished READ hasFinished NOTIFY countsChanged FINAL)
  /** For the downloads to come; kept for the next run. */
  Q_PROPERTY(
      Quality quality READ quality WRITE setQuality NOTIFY qualityChanged FINAL)
  /**
   * Prioritize downloads (the user, 2026-12-27: "trava o app e deixa ele 100%
   * só no download"): its stage and what its screen shows. Nothing of it is
   * kept for the next run.
   */
  Q_PROPERTY(RushStage rushStage READ rushStage NOTIFY rushChanged FINAL)
  /** rushStage is Rushing: the Downloads tab hides its combo. */
  Q_PROPERTY(bool prioritized READ prioritized NOTIFY rushChanged FINAL)
  /** The downloads in the mode, and those over of them (failed included). */
  Q_PROPERTY(int rushTotal READ rushTotal NOTIFY rushChanged FINAL)
  Q_PROPERTY(int rushDone READ rushDone NOTIFY rushChanged FINAL)
  Q_PROPERTY(int rushFailed READ rushFailed NOTIFY rushChanged FINAL)
  /** What is left at the pace so far, in ms; -1 until the first is over. */
  Q_PROPERTY(double rushLeftMs READ rushLeftMs NOTIFY rushChanged FINAL)
  /** The Pythons open now, of each kind. */
  Q_PROPERTY(int galleryDlOpen READ galleryDlOpen NOTIFY rushChanged FINAL)
  Q_PROPERTY(int ytDlpOpen READ ytDlpOpen NOTIFY rushChanged FINAL)
  /**
   * What the rule sees free for one more Python (priorityrule.h), and the
   * weight of each kind (0 until measured), in bytes.
   */
  Q_PROPERTY(qint64 freeBytes READ freeBytes NOTIFY rushChanged FINAL)
  Q_PROPERTY(qint64 galleryDlBytes READ galleryDlBytes NOTIFY rushChanged FINAL)
  Q_PROPERTY(qint64 ytDlpBytes READ ytDlpBytes NOTIFY rushChanged FINAL)
  /** Stopped by Android's limit on the service (6 hours a day). */
  Q_PROPERTY(bool rushTimedOut READ rushTimedOut NOTIFY rushChanged FINAL)

 public:
  enum Role {
    kTitleRole = Qt::UserRole + 1,
    kStatusRole,   /**< Status. */
    kProgressRole, /**< 0 to 1; -1 while unknown. */
    kDetailRole,   /**< Under the title: size and speed, the error… */
    kFileRole,     /**< The saved file, once done. */
    /**
     * For the drawer's frames (ThumbService): the saved file's picture, or
     * until then the page's; its shape (width / height, 0 unknown) and
     * length (ms, -1 unknown).
     */
    kThumbnailRole,
    kAspectRole,
    kDurationRole,
    kExtRole, /**< "mp4", "m4a" (the audio alone) until the file is known. */
  };

  /**
   * Not kQueued: QML only reaches enum values that start with a capital.
   * Paused last: the numbers are saved (downloads.json).
   */
  enum Status { Queued, Running, Done, Failed, Cancelled, Paused };
  Q_ENUM(Status)
  /**
   * The tallest video wanted (H.264 and AAC preferred, which the phone
   * decodes in hardware), or the audio alone.
   */
  enum Quality { Up1080, Up720, Up480, AudioOnly };
  Q_ENUM(Quality)
  /**
   * The two folders a download goes to: videos, GIFs and audio, or the other
   * pictures.
   */
  enum FolderKind { Videos, Pictures };
  Q_ENUM(FolderKind)
  /**
   * Prioritize downloads: off; under way; over, the queue empty; stopped
   * (Stop, or Android's limit on the service).
   */
  enum RushStage { RushIdle, Rushing, RushFinished, RushStopped };
  Q_ENUM(RushStage)

  /**
   * Downloads running at once, each a yt-dlp (a Python process of
   * youtubedl-android's) or a libcurl transfer. 4 from 2026-11-18 to
   * 2026-12-22, each also reading its post (a gallery-dl, another Python
   * process), which made the phone hang (the user: "divide 2 threads para
   * download, 2 threads para identificar o arquivo ... são 4 threads para
   * download que trava o celular").
   */
  static constexpr int kDefaultRunning = 2;
  /**
   * What the user may choose instead (2026-12-27: "coloca um combo de
   * quantas threads pra download"), up to the rush mode's ceiling.
   */
  static constexpr int kMinRunning = 1;
  static constexpr int kMaxChoice = 6;
  /** Threads of each stage: as many as may ever run at once. */
  static constexpr int kThreadsPerStage = 6;
  /**
   * Posts identified at once, on threads of their own: rule34's API or
   * gallery-dl's metadata only (the file's link, md5 and tags), before the
   * download.
   */
  static constexpr int kMaxIdentifying = 2;

  explicit DownloadManager(QObject* parent = nullptr);
  ~DownloadManager() override;

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  /** The folder downloads of kind go to: the one chosen, else the default. */
  QString folderOf(FolderKind kind) const;
  /** Chooses it, kept for the next run; empty goes back to the default. */
  void setFolder(FolderKind kind, const QString& path);
  QString videoFolder() const { return folderOf(Videos); }
  QString pictureFolder() const { return folderOf(Pictures); }
  /**
   * Settings' row: Android's folder picker for kind (folderpicker.h); its
   * answer comes back to setFolderFromTree(). Elsewhere only the signal.
   */
  Q_INVOKABLE void chooseFolder(owl::jobs::DownloadManager::FolderKind kind);
  /**
   * The picker's answer, a tree URI: its folder when it is on the phone's
   * own storage (treepath.h); else folderRefused() and false.
   */
  bool setFolderFromTree(FolderKind kind, const QString& tree_uri);
  QString videoFolderName() const;
  QString pictureFolderName() const;
  int active() const;
  int maxRunning() const { return max_running_.load(); }
  /**
   * Clamped to kMinRunning..kMaxChoice and kept. Raised, those waiting
   * start; lowered, those running go on, and the next waits below it.
   */
  void setMaxRunning(int count);

  RushStage rushStage() const { return rush_stage_; }
  bool prioritized() const { return rush_stage_ == Rushing; }
  int rushTotal() const { return static_cast<int>(rush_ids_.size()); }
  int rushDone() const { return static_cast<int>(rush_over_.size()); }
  int rushFailed() const { return static_cast<int>(rush_failed_.size()); }
  double rushLeftMs() const;
  int galleryDlOpen() const { return rush_numbers_.open[0]; }
  int ytDlpOpen() const { return rush_numbers_.open[1]; }
  qint64 freeBytes() const { return rush_numbers_.free; }
  qint64 galleryDlBytes() const { return rush_numbers_.weight[0]; }
  qint64 ytDlpBytes() const { return rush_numbers_.weight[1]; }
  bool rushTimedOut() const { return rush_timed_out_; }
  int paused() const;
  bool hasFinished() const;
  Quality quality() const { return quality_; }
  void setQuality(Quality quality);

  /**
   * Queues text if it is an http(s) link; false if it isn't. A list's page (a
   * playlist, an album of YouTube Music) becomes a download a video, once
   * yt-dlp read it.
   */
  Q_INVOKABLE bool download(const QString& text);
  /**
   * The same, and once saved the video is converted to 1080p if it is past
   * the hardware decoder (Image Board Helper's ⚡ 1080p).
   */
  Q_INVOKABLE bool downloadAndReduce(const QString& text);
  /**
   * download() or downloadAndReduce() for a link opened from Image Board
   * Helper with its post (the intent's POST_URL, POST_SITE and POST_ID
   * extras): the post's page (made from site and id if it isn't a web
   * link), its site (the host, rule34.xxx) and its id. Without site or id
   * there is no post. False if text isn't an http(s) link.
   */
  Q_INVOKABLE bool downloadPost(const QString& text, bool reduce,
                                const QString& postUrl, const QString& site,
                                const QString& id);

  /**
   * Image Board Helper's server (ScriptBridge): link, downloaded with referer
   * (if not empty) sent as Referer, which the site's fast host wants, listed
   * as title (if not empty) instead of the file's name; reduce as
   * downloadAndReduce. The download's id, or 0 if link isn't http(s).
   */
  int queue(const QUrl& link, const QUrl& referer, const QString& title,
            bool reduce);
  /**
   * The same for an image board's post (the script's trigger, 2026-11-25):
   * with its tags, downloaded as above and then imported (the tags into the
   * file and MediaDb); without them, through gallery-dl. A post MediaDb
   * already has is not downloaded again.
   */
  int queue(const QUrl& link, const QUrl& referer, const QString& title,
            bool reduce, const owl::library::post::PostInfo& post);
  /**
   * The server's post (ScriptBridge): page and the post as the protocol
   * wrote it, gallery-dl's JSON (src/ts/bridge.mts), read as its .json is;
   * without a page, a plain download. As queue().
   */
  int queueScriptPost(const QUrl& link, const QUrl& referer,
                      const QString& title, bool reduce, const QUrl& page,
                      const QByteArray& postJson);
  /** The post row downloads: its page; empty without a post. */
  Q_INVOKABLE QString postAt(int row) const;
  /**
   * The menu's "Open post page": row's post page in the browser
   * (QDesktopServices; on Android the default browser). Nothing without a
   * post.
   */
  Q_INVOKABLE void openPost(int row) const;
  /**
   * Whether row is a download done before the posts' tags, whose tags can be
   * filled in (gallery-dl, the metadata only). Such a download is done,
   * has the script's title, `<site> <id>`, and no post. Whether MediaDb has
   * its file is asked off the GUI thread when filling: one it has gets that
   * post, without gallery-dl.
   */
  Q_INVOKABLE bool canFillTags(int row) const;
  Q_INVOKABLE void fillTags(int row);
  /** A download the list still has, by id, for the server. */
  struct State {
    Status status = Queued;
    double progress = -1; /**< 0 to 1; -1 while unknown. */
    QUrl file;            /**< Once done. */
    QString detail;       /**< The error, once failed. */
    bool reduce = false;  /**< Converted once saved. */
  };
  std::optional<State> state(int id) const;
  /**
   * The status of the newest download of the post whose page is page, for
   * the server's /v1/known; none when the list has no download of it.
   */
  std::optional<Status> postStatus(const QUrl& page) const;
  /**
   * Cancels the download id when it is waiting, running or paused, as
   * cancel() does, for the server's /v1/cancel; whether it stopped.
   */
  bool cancelById(int id);
  /**
   * Pauses one waiting or in progress: its run stops, its work (the part
   * downloaded) stays for resume(), kept across runs of the app.
   */
  Q_INVOKABLE void pause(int row);
  /** A paused one goes on from where it stopped. */
  Q_INVOKABLE void resume(int row);
  /**
   * Every one waiting or in progress; then every paused one, the oldest
   * first.
   */
  Q_INVOKABLE void pauseAll();
  Q_INVOKABLE void resumeAll();
  /**
   * The folder row's download works in (the part file, yt-dlp's temp:):
   * for the tests.
   */
  QString workPath(int row) const;
  /** Stops a download waiting or in progress; its partial file goes. */
  Q_INVOKABLE void cancel(int row);
  /** Takes a download off the list, cancelled first; a saved file stays. */
  Q_INVOKABLE void remove(int row);
  /**
   * The ↺ of one that failed or was cancelled: queued again, the same page,
   * quality and conversion (downloadAndReduce).
   */
  Q_INVOKABLE void retry(int row);
  /** Whether row failed or was cancelled (its ↺ and "Try again"). */
  Q_INVOKABLE bool canRetry(int row) const;
  /**
   * The page row downloads, as text (the menu's "Copy link"); empty out of
   * range.
   */
  Q_INVOKABLE QString linkAt(int row) const;
  Q_INVOKABLE void clearFinished();

  /**
   * Prioritize downloads: every one not over goes (resumeAll()), its
   * downloads open as many Pythons as the memory free holds (mayOpen(), up
   * to kPythonCap), at the app's normal priority, until the queue is empty.
   */
  Q_INVOKABLE void prioritize();
  /** Back to maxRunning at a time; nothing running is stopped. */
  Q_INVOKABLE void stopPriority();
  /** The mode's screen closed: from RushFinished or RushStopped to RushIdle. */
  Q_INVOKABLE void closeRush();
  /**
   * For the tests: where the mode reads the memory free and the Pythons
   * open, in place of Android's and owl::async::processes(). Before
   * prioritize().
   */
  void setRushSourceForTest(
      std::function<owl::core::MemoryNow()> memory,
      std::function<std::vector<owl::async::process_info>()> processes);
  /** For the tests: as DownloadService.onTimeout() does. */
  static void serviceTimedOutForTest();

 signals:
  void countsChanged();
  void maxRunningChanged();
  void rushChanged();
  void qualityChanged();
  void foldersChanged();
  void folderChoiceAsked(owl::jobs::DownloadManager::FolderKind kind);
  /**
   * A folder picked off the phone's own storage, which the downloads can't
   * write by path.
   */
  void folderRefused();
  /**
   * A download finished, saved as file (Main.qml offers a conversion when it
   * is past the hardware decoder, or starts one for reduce).
   */
  void saved(const QUrl& file, bool reduce);
  /** A download failed (UiSounds). */
  void lost();
  /**
   * A link went into the list (the online list takes it, Main.qml), and
   * later yt-dlp's name for it.
   */
  void linkAdded(const QUrl& page);
  void linkNamed(const QUrl& page, const QString& title);
  /** A list to download couldn't be read; message is the user's. */
  void listFailed(const QString& message);

 private:
  /** Reads the list page is and queues each of its videos. */
  void downloadList(const QUrl& page);

  /**
   * What fetches a download: yt-dlp (pages, videos, sound), or libcurl for
   * a link straight to a picture (GIF included), which needs no yt-dlp.
   */
  enum class Engine { kYtDlp, kCurl };
  static Engine engineOf(const QUrl& page);
  /** The engine's name in the log: curl or yt-dlp. */
  static QString engineName(Engine engine);

  struct Entry {
    int id = 0;
    Engine engine = Engine::kYtDlp;
    QUrl page;
    QString title; /**< The link's, until yt-dlp names the file. */
    Status status = Queued;
    Quality quality = Up1080;
    double progress = -1;
    QString detail;
    QUrl file;
    bool reduce = false; /**< Converted once saved (downloadAndReduce). */
    QUrl referer;        /**< Sent as Referer (queue()). */
    /**
     * The title was given (queue()): yt-dlp's name for the file doesn't
     * replace it.
     */
    bool named = false;
    /**
     * Its run now: a number of its own each time it is queued (the id
     * stays, which the userscript's server follows); what an older run
     * reports is no longer this entry's.
     */
    int run = 0;
    /**
     * The key of its work folder (workPathOf), kept across pauses, retries
     * after a failure and runs of the app: the part downloaded is there.
     */
    QString work;
    /**
     * The image board's post it downloads (queue() with a post; post.post
     * empty without one), or whose tags fillTags() brought: its page, and
     * the tags the script sent.
     */
    owl::library::post::PostInfo post;
    /** fillTags() under way: no second one. */
    bool filling = false;
  };
  /** What a thread does to a job: read its post, or download its file. */
  enum class Stage { kIdentify, kDownload };
  struct Job {
    Stage stage = Stage::kDownload;
    /** Identified: page is the file's own link, post its facts and tags. */
    bool identified = false;
    int id = 0;
    Engine engine = Engine::kYtDlp;
    int run = 0;
    QString work;
    QUrl page;
    Quality quality = Up1080;
    QUrl referer;
    owl::library::post::PostInfo post; /**< Entry::post. */
    /** fillTags(): the post's metadata only, for file. */
    bool fill = false;
    QString file;
  };
  struct Outcome {
    QString file;  /**< The saved file's path. */
    QString error; /**< Empty when it worked. */
    bool cancelled = false;
    bool paused = false; /**< Stopped by pause() or by closing the app. */
    /** Done: the list's words in place of the size (a post's tags). */
    QString note;
    /** A post the database had: nothing was downloaded. */
    bool already = false;
    /** fillTags(): the post the tags came from. */
    std::optional<owl::library::post::PostInfo> post;
  };

  friend class ::TestDownloadManager;
  /**
   * The Python job opens, if any: reading a post (or fill), gallery-dl
   * unless rule34's API reads it with the user's key; a post's download
   * unread, gallery-dl; a download by yt-dlp, yt-dlp; by libcurl, none.
   */
  static std::optional<PythonKind> pythonOf(const Job& job);

  /** Queues entry (its page an http(s) link); its id. */
  int add(Entry entry);
  /** A thread of stage: takes the next job of that stage, until quit_. */
  void run(Stage stage);
  /** What identify() found of a post, or why nothing. */
  struct Identified {
    std::optional<owl::library::post::PostInfo> info;
    QString error;
  };
  /**
   * The post's file and tags without the file: rule34's API with the
   * user's key (typed tags), else gallery-dl's metadata only.
   */
  Identified identify(const Job& job);
  /**
   * A post's first stage: its outcome when nothing is to be downloaded (the
   * database has the post, or its file by md5); else none, and job made
   * ready for the download stage (identified when its file was found).
   */
  std::optional<Outcome> identifyPost(Job& job);
  /** An identified post: its file by its link, then imported with its tags. */
  Outcome fetchIdentified(const Job& job);
  /**
   * fetchFile() and the import with job.post's tags, downloaded again,
   * untagged, when writing them may have damaged the file.
   */
  Outcome fetchAndImport(const Job& job);
  Outcome fetch(const Job& job);
  /**
   * A picture's download, by libcurl (filefetch): into the work folder's
   * part file, then moved to the pictures' folder (a GIF's: the videos').
   */
  Outcome fetchCurl(const Job& job);
  /** The file of job's link: fetchCurl() for a picture, else fetch(). */
  Outcome fetchFile(const Job& job);
  /** The log's line for how job ended, after ms. */
  static void logOutcome(const Job& job, const Outcome& outcome, qint64 ms);
  /**
   * An image board's post: nothing when MediaDb has it; with the script's
   * tags, fetchFile() and then the import (postimport.h), the file
   * downloaded again when writing the tags may have damaged it; without
   * them, fetchGallery(), and fetchFile() untagged when that fails.
   */
  Outcome fetchPost(const Job& job);
  /** The post by gallery-dl, file and tags, imported into the folders. */
  Outcome fetchGallery(const Job& job);
  /** fillTags()' run: gallery-dl's metadata only, imported for job.file. */
  Outcome fillPost(const Job& job);
  /** Whether job was cancelled or paused (locks mutex_). */
  bool stopped(const Job& job) const;
  /** Kills whichever process (yt-dlp, gallery-dl) runs for run. */
  static void stopProcess(int run);
  /** The list's words for a post imported: its tags, or where they went. */
  static QString tagsNote(const QString& file, int tags, bool in_file);
  /**
   * Applies change to job's entry on the GUI thread, from any thread;
   * nothing once it is paused, cancelled, off the list or run again.
   */
  void post(const Job& job, std::function<void(Entry&)> change);
  void finish(const Job& job, const Outcome& outcome);
  /**
   * A run over: its marks cleared, stopped or paused as asked, logged, and
   * finish() (finishFill()) on the GUI thread.
   */
  void finishRun(const Job& job, Stage stage, Outcome outcome, qint64 ms);
  /**
   * Whether a thread of job's stage may take it now (mutex_ held): fewer
   * of that stage taken than kMaxIdentifying, or than maxRunning.
   */
  bool mayTake(const Job& job) const;
  /** A job taken, as the mode counts it (opened_). */
  struct Opened {
    std::optional<PythonKind> python;
    QString host;
    std::chrono::steady_clock::time_point at;
  };
  /** sample_ with opened_'s Pythons counted in (mutex_ held). */
  RushSample rushSample() const;
  /** The jobs taken on host (mutex_ held). */
  int openOn(const QString& host) const;
  /**
   * run's job out of opened_ (mutex_ held): its Python, if any, measured now
   * that it ended, and logged in the mode with its kind's peak.
   */
  void endPython(int run);
  /** In the mode, a thread waiting for the rule looks again this often. */
  static constexpr unsigned long kRushRecheckMs = 2000;
  /**
   * The rush thread's tick: the memory and the Pythons read, sample_
   * written, the threads woken, the numbers sent to the GUI thread.
   */
  void sampleRush();
  /**
   * The mode over in stage (RushFinished, RushStopped): its thread gone, the
   * sites' limits cleared, maxRunning at a time again.
   */
  void endRush(RushStage stage);
  /** RushFinished once nothing of the mode waits nor runs. */
  void checkRushEnd();
  /** An entry out of the mode (paused, cancelled, taken off the list). */
  void leaveRush(int id);
  /** An entry queued in the mode (resumed, tried again, new): in it. */
  void joinRush(int id);
  /** DownloadService.onTimeout(), from any thread. */
  static void serviceTimedOut();
  /** fillTags()' end: the post kept on the entry, or why not. */
  void finishFill(const Job& job, const Outcome& outcome);
  /**
   * The folder of a work key, under the app's data kept out of Android's
   * backup and cache (workRoot()).
   */
  static QString workPathOf(const QString& work);
  /** Removes a work folder, off the GUI thread. */
  static void dropWork(const QString& work);
  /**
   * Where gallery-dl writes a work's post (the file and its .json, a
   * temporary cache), beside the work folders: `<workRoot>/gallerydl/<work>`.
   */
  static QString galleryPathOf(const QString& work);
  /**
   * What gallery-dl runs killed with the app left, gone before any job
   * starts (the first download thread, then leftovers_gone_).
   */
  void dropGalleryLeftovers();
  int rowOf(int id) const;
  /**
   * The download of post (canonicalPost()) on its way or saved, its file
   * still there; 0 for none.
   */
  int downloadOfPost(const QUrl& post) const;
  /** Hands entry to the download thread. */
  void enqueue(const Entry& entry);
  /** The list, for the next run. */
  void save();
  void load();
  /**
   * DownloadService: on while any download is waiting or under way, its
   * notification showing the one under way.
   */
  void updateService();

  /** What a download's frame shows: the saved file, or its page until then. */
  static QUrl pictureOf(const Entry& entry);
  static owl::media::thumbs::ThumbService::Facts factsOf(const Entry& entry);
  /** ThumbService learnt the shapes or lengths of sources. */
  void factsChanged(const QList<QUrl>& sources);

  /**
   * The folder a download of kind goes to now, and whether it was chosen
   * (a chosen one that went away fails the download; the default is made).
   */
  struct Destination {
    QString path;
    bool chosen = false;
  };
  Destination destinationOf(FolderKind kind) const;

  QList<Entry> entries_;
  int next_id_ = 1;
  int list_run_ = 0; /**< The last downloadList()'s run; 0: none yet. */
  Quality quality_ = Up1080;
  QSettings settings_;
  /** maxRunning: written on the GUI thread, read by the threads. */
  std::atomic<int> max_running_{kDefaultRunning};
  /** downloads.json (after entries_: its last write reads them). */
  owl::core::StateFile list_file_;
  /** DownloadService.kt's, with the progress. */
  owl::android::notify::ProgressNotification service_{
      OWL_JNI_CLASS("DownloadService"), "download notification"};

  /** kThreadsPerStage of each stage, each taking the next job it may. */
  std::vector<std::unique_ptr<owl::async::thread<QThread>>> threads_;
  /**
   * Guards what follows, shared with the threads (mutable: destinationOf()).
   */
  mutable owl::core::Mutex mutex_{"the downloads"};
  QWaitCondition wake_;
  QList<Job> queue_;
  /** The runs in progress, those to cancel and those to pause, by run. */
  QSet<int> running_;
  QSet<int> cancelled_;
  QSet<int> paused_;
  /**
   * The work folders a run is using: a job of the same one waits for it
   * to end (a resume right after a pause).
   */
  QSet<QString> busy_works_;
  /** The jobs each stage's threads hold now, by Stage. */
  std::array<int, 2> taking_{};
  /** Every job taken, by run. */
  QHash<int, Opened> opened_;
  /** Prioritize downloads is on: mayTake() goes by its rule. */
  bool rushing_ = false;
  /** The rush thread's last reading: the memory, and the weights. */
  RushSample sample_;
  /** The most a Python of each kind held in the mode, by PythonKind. */
  std::array<qint64, 2> peak_{};
  /**
   * A Python of each kind ran kMeasuredAfter, or ended, in the mode: peak_
   * is its weight.
   */
  std::array<bool, 2> measured_{};
  /** The sites that refused in the mode. */
  SiteLimits site_limits_;
  bool quit_ = false;
  /** dropGalleryLeftovers() is done: the threads may take jobs. */
  bool leftovers_gone_ = false;
  /**
   * The folders chosen, by FolderKind; empty for the default. Read by the
   * download thread when a download starts.
   */
  std::array<QString, 2> folders_;
  /** Where the rush thread reads (setRushSourceForTest()). */
  std::function<owl::core::MemoryNow()> rush_memory_;
  std::function<std::vector<owl::async::process_info>()> rush_processes_;
  // The mode, on the GUI thread.
  RushStage rush_stage_ = RushIdle;
  /**
   * The entries in the mode, by id; those of them over (done or failed),
   * and those failed. A ↺ in the mode takes one back from the last two.
   */
  QSet<int> rush_ids_;
  QSet<int> rush_over_;
  QSet<int> rush_failed_;
  /** Since prioritize(), for rushLeftMs(). */
  QElapsedTimer rush_clock_;
  bool rush_timed_out_ = false;
  /** What the rush thread read last, for the properties. */
  struct RushNumbers {
    std::array<int, 2> open{};
    std::array<qint64, 2> weight{};
    qint64 free = 0;
  };
  RushNumbers rush_numbers_;
  /** Reads the memory and the Pythons each second, while Rushing. */
  std::unique_ptr<owl::async::thread<QThread>> rush_thread_;
  /** downloadList()'s reads; last, so it ends before the rest goes. */
  owl::async::Errand listing_{"download list"};
};

}  // namespace owl::jobs

#endif  // DOWNLOADMANAGER_H
