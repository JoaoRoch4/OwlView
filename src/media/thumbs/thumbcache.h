// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBCACHE_H
#define THUMBCACHE_H

#include <qqmlregistration.h>

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <atomic>
#include <memory>
#include <vector>

#include "owl/external/qt/async/thread.h"
#include "progressnotification.h"
#include "thumbservice.h"

namespace owl::media::thumbs {

/**
 * Every thumbnail the gallery still lacks, made at once (the user,
 * 2026-12-24: "um botão chamado criar cache de thumbnails, que ele trava o app
 * praticamente e fica só criando thumbnails com 100% do processador", "até em
 * segundo plano"): a thread a core and one more, at the app's own priority,
 * each taking the next file from the picture to the page on the disk
 * (ThumbService::makePage()). ThumbCacheDialog.qml covers the app meanwhile;
 * off the screen, ThumbCacheService.kt keeps it going.
 */
class ThumbCache : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  enum Stage {
    Idle,
    Looking, /**< For what has no page. */
    Making,
    Finished,
    Stopped, /**< stop(); what was made stays. */
    Full,    /**< No more room for pages. */
  };
  Q_ENUM(Stage)

  Q_PROPERTY(Stage stage READ stage NOTIFY stageChanged FINAL)
  /** Looking or Making. */
  Q_PROPERTY(bool running READ running NOTIFY stageChanged FINAL)
  /** The files without a page when it started, and how many are through. */
  Q_PROPERTY(int total READ total NOTIFY progressChanged FINAL)
  Q_PROPERTY(int done READ done NOTIFY progressChanged FINAL)
  /** Of those through, the ones with no picture to show. */
  Q_PROPERTY(int without READ without NOTIFY progressChanged FINAL)
  /** It stopped (Full) for the phone's storage, not the pages' own limit. */
  Q_PROPERTY(bool storageSpent READ storageSpent NOTIFY stageChanged FINAL)
  /** How long it still takes at this pace, in ms; -1 while unknown. */
  Q_PROPERTY(double leftMs READ leftMs NOTIFY progressChanged FINAL)

  /** Where the work comes from: ThumbService's, or a test's own. */
  struct Source {
    QList<QUrl> (*missing)();
    ThumbService::PageMade (*make)(const QUrl& source);
  };

  explicit ThumbCache(QObject* parent = nullptr);
  ThumbCache(Source source, int threads, QObject* parent = nullptr);
  /** Waits for the file each thread is on. */
  ~ThumbCache() override;

  Stage stage() const { return stage_; }
  bool running() const { return stage_ == Looking || stage_ == Making; }
  int total() const { return static_cast<int>(files_.size()); }
  int done() const { return done_; }
  int without() const { return without_; }
  bool storageSpent() const { return storage_spent_; }
  double leftMs() const;
  /**
   * The notification's: how far it is and a file under way (the user,
   * 2026-12-25: "eu queria que ela mostrasse qual é o arquivo que está sendo
   * processado"): each thread is on one, and this is the last one taken.
   * Empty until the files are known.
   */
  QString notificationText() const;

  Q_INVOKABLE void start();
  /** Each thread ends the file it is on; Stopped once they all have. */
  Q_INVOKABLE void stop();

 signals:
  void stageChanged();
  void progressChanged();

 private:
  void setStage(Stage stage);
  void begin(const QList<QUrl>& files); /**< Looking is over. */
  void work(std::atomic<int>& on);      /**< A thread's; on: its on_. */
  void finish();                        /**< The last thread is through. */
  void show();                          /**< The progress, told. */

  const Source source_;
  const int threads_;
  Stage stage_ = Idle;
  /** Only changed while no thread runs. */
  QList<QUrl> files_;
  std::atomic<int> next_ = 0;
  std::atomic<int> done_ = 0;
  std::atomic<int> without_ = 0;
  std::atomic<int> working_ = 0; /**< The threads not through yet. */
  /** The file each thread is on, counted from 1; 0: through, or not begun. */
  std::vector<std::atomic<int>> on_;
  std::atomic<bool> stop_ = false;
  std::atomic<bool> full_ = false;
  std::atomic<bool> storage_spent_ = false;
  QElapsedTimer took_;
  QTimer tick_;
  owl::android::notify::ProgressNotification service_;
  /** Last: joined before what they touch goes. */
  std::vector<std::unique_ptr<owl::async::thread<QThread>>> crew_;
};

}  // namespace owl::media::thumbs

#endif  // THUMBCACHE_H
