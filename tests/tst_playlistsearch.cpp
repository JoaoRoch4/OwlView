// SPDX-License-Identifier: BSD-3-Clause

#include <QDateTime>
#include <QFile>
#include <QFileDevice>
#include <QList>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "entryorder.h"
#include "mediadb.h"
#include "medialist.h"
#include "playlistmodel.h"
#include "playlistsearch.h"
#include "playqueue.h"

namespace {

QUrl mediaUrl(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

QString nameAt(const owl::library::playlist::PlaylistSearch& search, int row) {
  return search.data(search.index(row, 0), owl::library::MediaList::kNameRole)
      .toString();
}

// Every name the search shows, in order.
QStringList namesOf(const owl::library::playlist::PlaylistSearch& search) {
  QStringList names;
  for (int row = 0; row < search.rowCount(); ++row) {
    names.append(nameAt(search, row));
  }
  return names;
}

// A database with blonde on /m/a.mp4 and red_hair on /m/b.mp4, and a list
// of those two and /m/Blonde_c.mp4 (no tags), searched.
struct Tagged {
  QTemporaryDir dir;
  owl::library::database::MediaDb db{dir.filePath(QStringLiteral("media.db"))};
  owl::library::playlist::PlaylistModel list;
  owl::library::playlist::PlaylistSearch search;

  Tagged() {
    QVERIFY(db.putFileTags(mediaUrl("a.mp4").toLocalFile(), 1,
                           {{QString(), QStringLiteral("blonde")}}));
    QVERIFY(db.putFileTags(mediaUrl("b.mp4").toLocalFile(), 1,
                           {{QString(), QStringLiteral("red_hair")}}));
    list.append(
        {mediaUrl("a.mp4"), mediaUrl("b.mp4"), mediaUrl("Blonde_c.mp4")});
    search.setList(&list);
  }
};

}  // namespace

class TestPlaylistSearch : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Any MediaList, not only a playlist; each row knows its place in it.
  void filtersAnyMediaListByName() {
    owl::library::playlist::PlaylistModel list;
    list.append(
        {mediaUrl("Alpha.mp4"), mediaUrl("beta.mp4"), mediaUrl("Gamma.mp4")});
    owl::library::playlist::PlaylistSearch search;
    search.setList(&list);
    search.setText(QStringLiteral("A"));
    QCOMPARE(search.rowCount(), 3);  // In any case.
    search.setText(QStringLiteral("bet"));
    QCOMPARE(search.rowCount(), 1);
    QCOMPARE(search
                 .data(search.index(0, 0),
                       owl::library::playlist::PlaylistSearch::kListRowRole)
                 .toInt(),
             1);
    QCOMPARE(search.roleNames().value(
                 owl::library::playlist::PlaylistSearch::kListRowRole),
             QByteArray("listRow"));
  }

  // The search by tags (2026-12-08): a tag of the list's media finds them,
  // and the name still counts.
  void playlistFiltersByTag() {
    Tagged t;
    t.search.setText(QStringLiteral("blonde"));
    QTRY_COMPARE(
        namesOf(t.search),
        QStringList({QStringLiteral("a.mp4"), QStringLiteral("Blonde_c.mp4")}));
  }

  void playlistExcludes() {
    Tagged t;
    t.search.setText(QStringLiteral("-red_hair"));
    QTRY_COMPARE(
        namesOf(t.search),
        QStringList({QStringLiteral("a.mp4"), QStringLiteral("Blonde_c.mp4")}));
    // A filter narrows: every term met.
    t.search.setText(QStringLiteral("blonde -red_hair c"));
    QTRY_COMPARE(namesOf(t.search),
                 QStringList({QStringLiteral("Blonde_c.mp4")}));
  }

  // No tag, no operator: the whole text in the name, as before.
  void plainTextStaysByName() {
    Tagged t;
    t.list.append({mediaUrl("my video.mp4"), mediaUrl("video my.mp4")});
    t.search.setText(QStringLiteral("my video"));
    QTest::qWait(100);  // The tags come, and change nothing.
    QCOMPARE(namesOf(t.search), QStringList({QStringLiteral("my video.mp4")}));
  }

  void aPlaylistIsAPlayQueue() {
    owl::library::playlist::PlaylistModel list;
    QVERIFY(qobject_cast<owl::library::playlist::PlayQueue*>(&list));
    QVERIFY(list.reorderable());
    QVERIFY(list.clearable());
    QVERIFY(list.addable());
  }

  // The same role names in every list: the drawer's delegates read them.
  void everyListNamesItsRolesAlike() {
    owl::library::playlist::PlaylistModel list;
    const QHash<int, QByteArray> names = list.roleNames();
    QCOMPARE(names.value(owl::library::MediaList::kSourceRole),
             QByteArray("source"));
    QCOMPARE(names.value(owl::library::MediaList::kNameRole),
             QByteArray("name"));
    QCOMPARE(names.value(owl::library::MediaList::kIsLinkRole),
             QByteArray("isLink"));
  }

  void aLinkSaysSo() {
    owl::library::playlist::PlaylistModel list;
    list.append({mediaUrl("a.mp4"), QUrl(QStringLiteral("https://x.test/v"))});
    QVERIFY(!list.data(list.index(0), owl::library::MediaList::kIsLinkRole)
                 .toBool());
    QVERIFY(list.data(list.index(1), owl::library::MediaList::kIsLinkRole)
                .toBool());
    QCOMPARE(list.sources(),
             (QList<QUrl>{mediaUrl("a.mp4"),
                          QUrl(QStringLiteral("https://x.test/v"))}));
  }

  // The masonry's drag reaches the list through Reorderable (2026-12-16):
  // a playlist with every entry on show moves the entry; a search, a list
  // the user doesn't order or a chosen order lets no drag start.
  void aPlaylistIsReorderedThroughTheMasonry() {
    QSettings().remove(QStringLiteral("listOrder"));
    owl::library::playlist::PlaylistModel list;
    list.append(
        {mediaUrl("Alpha.mp4"), mediaUrl("beta.mp4"), mediaUrl("Gamma.mp4")});
    owl::library::playlist::PlaylistSearch search;
    search.setList(&list);
    auto* reorderable = qobject_cast<owl::library::Reorderable*>(&search);
    QVERIFY(reorderable != nullptr);
    QVERIFY(reorderable->canReorder());
    reorderable->move(0, 2);
    QCOMPARE(nameAt(search, 0), QStringLiteral("beta.mp4"));
    QCOMPARE(nameAt(search, 2), QStringLiteral("Alpha.mp4"));
    search.setText(QStringLiteral("a"));
    QVERIFY(!reorderable->canReorder());
    reorderable->move(0, 1);  // Ignored: the rows aren't the list's.
    search.setText(QString());
    QCOMPARE(nameAt(search, 0), QStringLiteral("beta.mp4"));
    search.setOrderKey(QStringLiteral("history"));
    search.sortBy(owl::library::MediaList::ByName, true);
    QVERIFY(!reorderable->canReorder());
  }

  // A fixed list's order (the drawer's sort on History, Online, Device):
  // the rows in it, each still knowing its place in the list.
  void aChosenOrderSortsTheRows() {
    QSettings().remove(QStringLiteral("listOrder"));
    owl::library::playlist::PlaylistModel list;
    list.append(
        {mediaUrl("Gamma.mp4"), mediaUrl("Alpha.mp4"), mediaUrl("beta.mp4")});
    owl::library::playlist::PlaylistSearch search;
    search.setList(&list);
    search.setOrderKey(QStringLiteral("history"));
    QVERIFY(!search.ordered());
    search.sortBy(owl::library::MediaList::ByName, true);
    QVERIFY(search.ordered());
    QCOMPARE(nameAt(search, 0), QStringLiteral("Alpha.mp4"));
    QCOMPARE(nameAt(search, 1), QStringLiteral("beta.mp4"));
    QCOMPARE(nameAt(search, 2), QStringLiteral("Gamma.mp4"));
    QCOMPARE(search
                 .data(search.index(0, 0),
                       owl::library::playlist::PlaylistSearch::kListRowRole)
                 .toInt(),
             1);
    search.sortBy(owl::library::MediaList::ByName, false);
    QCOMPARE(nameAt(search, 0), QStringLiteral("Gamma.mp4"));
  }

  // Kept for the next time, per list: another key keeps its own.
  void theOrderIsKeptPerList() {
    QSettings().remove(QStringLiteral("listOrder"));
    owl::library::playlist::PlaylistModel list;
    list.append({mediaUrl("b.mp4"), mediaUrl("a.mp4")});
    {
      owl::library::playlist::PlaylistSearch search;
      search.setList(&list);
      search.setOrderKey(QStringLiteral("device"));
      search.sortBy(owl::library::MediaList::ByName, true);
    }
    owl::library::playlist::PlaylistSearch device;
    device.setList(&list);
    device.setOrderKey(QStringLiteral("device"));
    QVERIFY(device.ordered());
    QCOMPARE(nameAt(device, 0), QStringLiteral("a.mp4"));
    owl::library::playlist::PlaylistSearch online;
    online.setList(&list);
    online.setOrderKey(QStringLiteral("online"));
    QVERIFY(!online.ordered());
    QCOMPARE(nameAt(online, 0), QStringLiteral("b.mp4"));
  }

  // "Newest first": the list's own order again, forgotten.
  void theListsOwnOrderComesBack() {
    QSettings().remove(QStringLiteral("listOrder"));
    owl::library::playlist::PlaylistModel list;
    list.append({mediaUrl("b.mp4"), mediaUrl("a.mp4")});
    owl::library::playlist::PlaylistSearch search;
    search.setList(&list);
    search.setOrderKey(QStringLiteral("history"));
    search.sortBy(owl::library::MediaList::ByName, true);
    search.ownOrder();
    QVERIFY(!search.ordered());
    QCOMPARE(nameAt(search, 0), QStringLiteral("b.mp4"));
    owl::library::playlist::PlaylistSearch again;
    again.setList(&list);
    again.setOrderKey(QStringLiteral("history"));
    QVERIFY(!again.ordered());
  }

  // What plays next follows the order shown, the whole list, the search
  // aside.
  void theOrderedSourcesAreTheWholeList() {
    QSettings().remove(QStringLiteral("listOrder"));
    owl::library::playlist::PlaylistModel list;
    list.append({mediaUrl("c.mp4"), mediaUrl("a.mp4"), mediaUrl("b.mp4")});
    owl::library::playlist::PlaylistSearch search;
    search.setList(&list);
    search.setOrderKey(QStringLiteral("device"));
    QCOMPARE(search.orderedSources(), list.sources());
    search.sortBy(owl::library::MediaList::ByName, true);
    search.setText(QStringLiteral("c"));
    QCOMPARE(search.rowCount(), 1);
    QCOMPARE(
        search.orderedSources(),
        QList<QUrl>({mediaUrl("a.mp4"), mediaUrl("b.mp4"), mediaUrl("c.mp4")}));
  }

  // A sort by date (size, folder) reads each file once: the device's
  // hundreds of videos would otherwise be read at every comparison, on the
  // GUI thread. A row that changes keeps the date read when the order was
  // picked; picking it again reads the files again.
  void eachFileIsReadOnce() {
    QSettings().remove(QStringLiteral("listOrder"));
    QTemporaryDir dir;
    const auto make = [&dir](const char* name, int seconds_ago) {
      const QString path = dir.filePath(QLatin1String(name));
      QFile file(path);
      if (file.open(QIODevice::WriteOnly)) {
        file.write("x");
        file.setFileTime(QDateTime::currentDateTime().addSecs(-seconds_ago),
                         QFileDevice::FileModificationTime);
      }
      return QUrl::fromLocalFile(path);
    };
    const QUrl a = make("a.mp4", 300);
    const QUrl b = make("b.mp4", 100);
    owl::library::playlist::PlaylistModel list;
    list.append({b, a});
    owl::library::playlist::PlaylistSearch search;
    search.setList(&list);
    search.setOrderKey(QStringLiteral("device"));
    search.sortBy(owl::library::MediaList::ByDate, true);  // Oldest first.
    QCOMPARE(nameAt(search, 0), QStringLiteral("a.mp4"));
    {
      QFile file(a.toLocalFile());
      QVERIFY(file.open(QIODevice::Append));
      QVERIFY(file.setFileTime(QDateTime::currentDateTime(),
                               QFileDevice::FileModificationTime));
    }
    // Its row changes, which sorts it again: by the date read before.
    list.describe(a, QStringLiteral("a.mp4"), -1, QUrl());
    QCOMPARE(nameAt(search, 0), QStringLiteral("a.mp4"));
    search.sortBy(owl::library::MediaList::ByDate, true);
    QCOMPARE(nameAt(search, 0), QStringLiteral("b.mp4"));
  }

  // With the app's database (MediaDb, which the walks fill), a sort by date
  // takes what it keeps and reads no file: here it says a.mp4 is the
  // newest, the file says the oldest.
  void theDatabaseSpeaksForTheFiles() {
    QSettings().remove(QStringLiteral("listOrder"));
    QTemporaryDir dir;
    const auto make = [&dir](const char* name, int seconds_ago) {
      const QString path = dir.filePath(QLatin1String(name));
      QFile file(path);
      if (file.open(QIODevice::WriteOnly)) {
        file.write("x");
        file.setFileTime(QDateTime::currentDateTime().addSecs(-seconds_ago),
                         QFileDevice::FileModificationTime);
      }
      return QUrl::fromLocalFile(path);
    };
    const QUrl a = make("a.mp4", 300);
    const QUrl b = make("b.mp4", 100);
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::library::FileFacts newest;
    newest.size = 1;
    newest.modified = QDateTime::currentMSecsSinceEpoch();
    newest.folder = dir.path();
    db.putFiles({{a.toLocalFile(), newest}});
    owl::library::playlist::PlaylistModel list;
    list.append({a, b});
    owl::library::playlist::PlaylistSearch search;
    search.setList(&list);
    search.setOrderKey(QStringLiteral("device"));
    search.sortBy(owl::library::MediaList::ByDate, true);  // Oldest first.
    QCOMPARE(nameAt(search, 0), QStringLiteral("b.mp4"));
  }
};

QTEST_MAIN(TestPlaylistSearch)
#include "tst_playlistsearch.moc"
