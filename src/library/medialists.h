// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIALISTS_H
#define MEDIALISTS_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QSet>
#include <QString>
#include <QUrl>
#include <memory>

#include "devicelist.h"
#include "historylist.h"
#include "medialist.h"
#include "onlinelist.h"
#include "playlistdata.h"
// Whole: library() and positions() return them from a QPointer, inline.
#include "playlistlibrary.h"
#include "playqueue.h"
#include "positionbook.h"
#include "statefile.h"
#include "tabs.h"

namespace owl::library::playlist {
class SnapshotQueue;
}  // namespace owl::library::playlist

namespace owl::library {

/**
 * The one place that knows every list: the playlists (PlaylistLibrary), the
 * history and the online list (made here), and the queue that plays. None of
 * them knows another; Main.qml hands this what PlayerSession played and
 * renamed, and the drawer what it shows. It keeps:
 * - what played, in the history and (links) the online list (record());
 * - renames and removals in every list (relocateAll(), removeAll());
 * - the saved positions of what some list holds, and only those
 *   (PositionBook::forgetAllBut, whenever a row leaves a list);
 * - the queue that plays, in queue.json, and that queue back at start
 *   (savedQueue);
 * - which tab the drawer shows: it is the drawer's Tabs (History, Online,
 *   Device, then a tab per playlist; current is the tab on show, and a tap
 *   on the one on show says reselected);
 * - once, the history and the online list seeded from the tabs of before
 *   2026-11-15 (seedsFrom), when neither file exists.
 */
class MediaLists : public owl::presentation::ui::Tabs, public QQmlParserStatus {
  Q_OBJECT
  QML_ELEMENT
  Q_INTERFACES(QQmlParserStatus)
  Q_PROPERTY(owl::library::playlist::PlaylistLibrary* library READ library WRITE
                 setLibrary NOTIFY libraryChanged FINAL)
  Q_PROPERTY(owl::library::home::PositionBook* positions READ positions WRITE
                 setPositions NOTIFY positionsChanged FINAL)
  Q_PROPERTY(owl::library::HistoryList* history READ history CONSTANT FINAL)
  Q_PROPERTY(owl::library::OnlineList* online READ online CONSTANT FINAL)
  /** The device's videos (MediaIndex's), the Device tab. */
  Q_PROPERTY(
      owl::library::database::DeviceList* device READ device CONSTANT FINAL)
  /** What plays (PlayerSession.queue): saved as queue.json. */
  Q_PROPERTY(owl::library::playlist::PlayQueue* queue READ queue WRITE setQueue
                 NOTIFY queueChanged FINAL)
  /**
   * The queue that played when the app last ran (a playlist, or a frozen
   * list made here), for PlayerSession to go on with; null for none.
   */
  Q_PROPERTY(owl::library::playlist::PlayQueue* savedQueue READ savedQueue
                 NOTIFY savedQueueChanged FINAL)
  /**
   * "history", "online", "device", or a playlist's id (its row as text,
   * until ids): Tabs::current, by the name the app knew it.
   */
  Q_PROPERTY(QString shownTab READ shownTab NOTIFY shownChanged FINAL)
  Q_PROPERTY(owl::library::MediaList* shownList READ shownList NOTIFY
                 shownChanged FINAL)
  /**
   * Where "Add file", "Add folder" and a folder's + put what they get: the
   * playlist on show, else the first one; null when there is none.
   */
  Q_PROPERTY(owl::library::playlist::PlaylistModel* addTarget READ addTarget
                 NOTIFY addTargetChanged FINAL)

 public:
  explicit MediaLists(QObject* parent = nullptr);
  ~MediaLists() override;

  void classBegin() override {}
  void componentComplete() override;

  owl::library::playlist::PlaylistLibrary* library() const { return library_; }
  void setLibrary(owl::library::playlist::PlaylistLibrary* library);
  owl::library::home::PositionBook* positions() const { return positions_; }
  void setPositions(owl::library::home::PositionBook* positions);
  HistoryList* history() const { return history_; }
  OnlineList* online() const { return online_; }
  owl::library::database::DeviceList* device() const { return device_; }
  owl::library::playlist::PlayQueue* queue() const { return queue_; }
  void setQueue(owl::library::playlist::PlayQueue* queue);
  owl::library::playlist::PlayQueue* savedQueue() const { return saved_queue_; }
  QString shownTab() const { return current(); }
  MediaList* shownList() const;
  owl::library::playlist::PlaylistModel* addTarget() const;

  Q_INVOKABLE void showTab(const QString& tab);
  /** Tabs': a tab opened (a tap, Back) is shown as showTab() shows it. */
  void setCurrent(const QString& key) override;
  /**
   * source played (title: a link's, if known): into the history, and into
   * the online list when it is a link.
   */
  Q_INVOKABLE void record(const QUrl& source, const QString& title);
  /** A link downloaded, not played: into the online list alone. */
  Q_INVOKABLE void recordLink(const QUrl& source);
  /** A link's name, as its download learnt it. */
  Q_INVOKABLE void nameLink(const QUrl& source, const QString& title);
  /** What a link's page says it is, for the history and the online list. */
  Q_INVOKABLE void describe(const QUrl& source, const QString& title,
                            qint64 duration_ms, const QUrl& image);
  /**
   * A file or folder was renamed or moved: every list follows it, and the
   * database (MediaDb::moveLater()).
   */
  Q_INVOKABLE void relocateAll(const QUrl& from, const QUrl& to);
  /** A file or folder is gone: it leaves every list. */
  Q_INVOKABLE void removeAll(const QUrl& url);

  QList<MediaList*> all() const;
  /** Every source some list (or the queue) holds. */
  QSet<QUrl> allSources() const;
  /** The name a list gives source (a link's title), else its file name. */
  QString nameFor(const QUrl& source) const;
  /** queue.json written now and waited for (the tests). */
  void flushForTesting();

 signals:
  void libraryChanged();
  void positionsChanged();
  void queueChanged();
  void savedQueueChanged();
  void shownChanged();
  void addTargetChanged();

 protected:
  QList<owl::presentation::ui::TabEntry> entriesNow() const override;
  /**
   * The tab on show after a playlist before it closed moves with it
   * (shownIndexChanged comes after the row is gone): never to the history
   * on the way.
   */
  Missing whenMissing() const override { return Missing::Keep; }

 private:
  /** A row left a list: the positions of what no list holds go. */
  void forgetRemoved();
  void watch(QAbstractItemModel* model);
  /**
   * The queue changed (another one, its entries or its current one): kept
   * as it is now, written within a second.
   */
  void noteQueue();
  void restoreQueue();
  /** shownChanged, when the tab or the list it names is another. */
  void announceShown();

  QPointer<owl::library::playlist::PlaylistLibrary> library_;
  QPointer<owl::library::home::PositionBook> positions_;
  HistoryList* history_;
  OnlineList* online_;
  owl::library::database::DeviceList* device_;
  QPointer<owl::library::playlist::PlayQueue> queue_;
  QPointer<owl::library::playlist::PlayQueue> saved_queue_;
  QString announced_tab_;
  QPointer<MediaList> announced_list_;
  QList<QMetaObject::Connection> queue_connections_;
  bool complete_ = false;
  owl::library::playlist::SavedQueue pending_queue_;
  /** Last: its destructor writes a last snapshot of the queue. */
  std::unique_ptr<owl::core::StateFile> queue_state_;
};

}  // namespace owl::library

#endif  // MEDIALISTS_H
