// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGSCAN_H
#define TAGSCAN_H

#include <qqmlregistration.h>

#include <QObject>
#include <QStringList>
#include <QThread>
#include <atomic>
#include <functional>
#include <memory>

class QJSEngine;
class QQmlEngine;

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

 public:
  /** The files a run looks at: main() hands the index's over. */
  using Source = std::function<QStringList()>;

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

  bool running() const { return running_; }
  bool hasKey() const;
  int total() const { return total_; }
  int checked() const { return checked_; }
  int tagged() const { return tagged_; }

  /** Looks the source's files up; nothing while a run goes or without a key. */
  Q_INVOKABLE void start();
  /** Ends the run after the file under way. */
  Q_INVOKABLE void stop();

 signals:
  void changed();

 private:
  /** A worker's report, on the GUI thread. */
  void report(int checked, int tagged);
  /** The worker ended. */
  void finished();

  Source source_;
  std::unique_ptr<QThread> worker_;
  std::shared_ptr<std::atomic_bool> stop_;
  bool running_ = false;
  int total_ = 0;
  int checked_ = 0;
  int tagged_ = 0;
};

}  // namespace owl::jobs

#endif  // TAGSCAN_H
