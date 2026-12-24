// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGSCAN_H
#define TAGSCAN_H

#include <owl/external/qt/async/thread.h>
#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QThread>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>

#include "posttags.h"

class QJSEngine;
class QQmlEngine;

namespace owl::library::database {
class MediaIndex;
}  // namespace owl::library::database

namespace owl::jobs {

/**
 * The tags of the files the user already has (the user's request of
 * 2026-12-10: "escanear os arquivos já existentes de forma retroativa"):
 * each rule34 file without its tags' types is looked up by rule34's API
 * (tagapi.h), by its post's id or its md5, and the tags go into the file
 * and the database as a download's do (importPost(), kSafe). The id comes
 * from the .json gallery-dl wrote beside the file, the post the database or
 * the file keeps, or the file's name (postname.h: gallery-dl's
 * `rule34_<id>_<md5>`, the script's `rule34_<id>`, an md5 in it; a name of
 * digits alone counts only when the post's md5 is the file's, worked out
 * here). Never the file's own md5 sent: the user's photos aren't the site's
 * business. One run at a time, on a thread of its own, a
 * request a second at most. A file that has its tags' types is passed
 * over, so a run stopped goes on where it was.
 *
 * Two kinds of run (2026-12-14): start() takes the index's files (Image
 * Board Helper's section); scanFolder() walks a folder of the user's, or
 * the whole storage, every level down (tagwalk.h; Settings → Files), and
 * keeps the files it finds for the search. Both read the tags inside a file
 * first (setTagReader()), and ask the API only with the key.
 */
class TagScan : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool running READ running NOTIFY changed FINAL)
  /** Whether the app has rule34's API key (the script's POST /v1/login). */
  Q_PROPERTY(bool hasKey READ hasKey NOTIFY changed FINAL)
  /** The files of the run. */
  Q_PROPERTY(int total READ total NOTIFY changed FINAL)
  /** The files the run looked at so far. */
  Q_PROPERTY(int checked READ checked NOTIFY changed FINAL)
  /** The files that got their tags. */
  Q_PROPERTY(int tagged READ tagged NOTIFY changed FINAL)
  /** scanFolder()'s folder; "" for the whole storage. */
  Q_PROPERTY(QString folder READ folder NOTIFY changed FINAL)
  /** The folder's name; "" for the whole storage (QML words that). */
  Q_PROPERTY(QString folderName READ folderName NOTIFY changed FINAL)

 public:
  /** The files a run looks at: main() hands the index's over. */
  using Source = std::function<QStringList()>;
  /** The tags inside the file at path (readFileTags(); a test's own). */
  using TagReader = QList<owl::library::post::PostTag> (*)(const QString& path);

  /**
   * No default parent: a type QML can make with no argument is made by
   * QML, which would then never call create() (main()'s, with the files).
   */
  explicit TagScan(QObject* parent);
  /** Stops a run and waits for the file under way. */
  ~TagScan() override;
  TagScan(const TagScan&) = delete;
  TagScan& operator=(const TagScan&) = delete;

  /** The one made last (main()'s); null when none is alive. */
  static TagScan* instance();
  static TagScan* create(QQmlEngine* engine, QJSEngine* script_engine);

  void setSource(Source source);
  /** Set once, before a run (main()): none reads no tags inside files. */
  void setTagReader(TagReader reader) { reader_ = reader; }
  /** The index redoAll() walks again before its scan; none, no walk. */
  void setIndex(owl::library::database::MediaIndex* index);

  bool running() const { return running_; }
  bool hasKey() const;
  int total() const { return total_; }
  int checked() const { return checked_; }
  int tagged() const { return tagged_; }
  QString folder() const { return folder_; }
  QString folderName() const;

  /** Keeps path as scanFolder()'s folder ("" the whole storage). */
  void setFolder(const QString& path);
  /**
   * The folder from the picker's tree URI; one off the phone's own storage
   * (an SD card, another app's provider) is refused: folderRefused().
   */
  bool setFolderFromTree(const QString& tree_uri);
  /** Android's folder picker (folderpicker.h); its answer comes back to
   * setFolderFromTree(). */
  Q_INVOKABLE void chooseFolder();

  /** Looks the source's files up; nothing while a run goes or without a key. */
  Q_INVOKABLE void start();
  /** Walks folder() every level down and looks its files up; nothing while
   * a run goes. Without the key, only the tags inside the files. */
  Q_INVOKABLE void scanFolder();
  /**
   * Starts over with a new database (the user's request of 2026-12-14:
   * "refazer tudo com db novo"): stops a run, MediaDb::reset() on a worker
   * (the old one kept as media.db.bak), the index's walk into the new one,
   * then scanFolder(). running() the whole way; stop() ends it.
   */
  Q_INVOKABLE void redoAll();
  /**
   * redoAll() in the same database (the user, 2026-12-24, of Redo
   * thumbnails: "já aproveita para refazer a metadata e o fichamento dos
   * arquivos e a estrutura de árvore e tudo"): what was read off the files is
   * forgotten and read again, the posts downloaded stay
   * (MediaDb::forgetFiles()).
   */
  Q_INVOKABLE void refile();
  /** Ends the run after the file under way. */
  Q_INVOKABLE void stop();

 signals:
  void changed();
  /** The picker gave a folder off the phone's storage. */
  void folderRefused();
  /** A run is over (stopped or done), after the last changed(). */
  void scanEnded();

 private:
  /** A worker's report, on the GUI thread. */
  /** Runs over files, or over what root holds when root isn't empty. */
  void launch(const QString& root, const QStringList& files);
  void setTotal(int total);
  void report(int checked, int tagged);
  /** The worker ended. */
  void finished();
  /** What a redo does to the database before the files are read again. */
  enum class Redo { kNewDatabase, kForgetFiles };
  void redo(Redo how);
  /** redo()'s database, on a worker; then afterReset(). */
  void resetDatabase(Redo how);
  /** Back on the GUI thread: the index's walk, or the scan at once. */
  void afterReset();
  /** The redo's scan, unless it was stopped meanwhile. */
  void scanAfterRedo();
  /** A run that ends with no scan (a redo stopped). */
  void endWithoutScan();

  Source source_;
  TagReader reader_ = nullptr;
  QString folder_;
  QPointer<owl::library::database::MediaIndex> index_;
  /** A redo asked while a scan went: once it ends. */
  std::optional<Redo> redo_pending_;
  /** redoAll() waits for the index's walk: stop() cuts it. */
  QMetaObject::Connection index_wait_;
  std::unique_ptr<owl::async::thread<QThread>> worker_;
  std::shared_ptr<std::atomic_bool> stop_;
  bool running_ = false;
  int total_ = 0;
  int checked_ = 0;
  int tagged_ = 0;
};

}  // namespace owl::jobs

#endif  // TAGSCAN_H
