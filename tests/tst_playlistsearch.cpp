// SPDX-License-Identifier: BSD-3-Clause

#include <QList>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>

#include "medialist.h"
#include "playlistmodel.h"
#include "playlistsearch.h"
#include "playqueue.h"

namespace {

QUrl mediaUrl(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

QString nameAt(const PlaylistSearch& search, int row) {
  return search.data(search.index(row, 0), MediaList::kNameRole).toString();
}

}  // namespace

class TestPlaylistSearch : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Any MediaList, not only a playlist; each row knows its place in it.
  void filtersAnyMediaListByName() {
    PlaylistModel list;
    list.append(
        {mediaUrl("Alpha.mp4"), mediaUrl("beta.mp4"), mediaUrl("Gamma.mp4")});
    PlaylistSearch search;
    search.setList(&list);
    search.setText(QStringLiteral("A"));
    QCOMPARE(search.rowCount(), 3);  // In any case.
    search.setText(QStringLiteral("bet"));
    QCOMPARE(search.rowCount(), 1);
    QCOMPARE(
        search.data(search.index(0, 0), PlaylistSearch::kListRowRole).toInt(),
        1);
    QCOMPARE(search.roleNames().value(PlaylistSearch::kListRowRole),
             QByteArray("listRow"));
  }

  void aPlaylistIsAPlayQueue() {
    PlaylistModel list;
    QVERIFY(qobject_cast<PlayQueue*>(&list));
    QVERIFY(list.reorderable());
    QVERIFY(list.clearable());
    QVERIFY(list.addable());
  }

  // The same role names in every list: the drawer's delegates read them.
  void everyListNamesItsRolesAlike() {
    PlaylistModel list;
    const QHash<int, QByteArray> names = list.roleNames();
    QCOMPARE(names.value(MediaList::kSourceRole), QByteArray("source"));
    QCOMPARE(names.value(MediaList::kNameRole), QByteArray("name"));
    QCOMPARE(names.value(MediaList::kIsLinkRole), QByteArray("isLink"));
  }

  void aLinkSaysSo() {
    PlaylistModel list;
    list.append({mediaUrl("a.mp4"), QUrl(QStringLiteral("https://x.test/v"))});
    QVERIFY(!list.data(list.index(0), MediaList::kIsLinkRole).toBool());
    QVERIFY(list.data(list.index(1), MediaList::kIsLinkRole).toBool());
    QCOMPARE(list.sources(),
             (QList<QUrl>{mediaUrl("a.mp4"),
                          QUrl(QStringLiteral("https://x.test/v"))}));
  }

  // A fixed list's order (the drawer's sort on History, Online, Device):
  // the rows in it, each still knowing its place in the list.
  void aChosenOrderSortsTheRows() {
    QSettings().remove(QStringLiteral("listOrder"));
    PlaylistModel list;
    list.append(
        {mediaUrl("Gamma.mp4"), mediaUrl("Alpha.mp4"), mediaUrl("beta.mp4")});
    PlaylistSearch search;
    search.setList(&list);
    search.setOrderKey(QStringLiteral("history"));
    QVERIFY(!search.ordered());
    search.sortBy(MediaList::ByName, true);
    QVERIFY(search.ordered());
    QCOMPARE(nameAt(search, 0), QStringLiteral("Alpha.mp4"));
    QCOMPARE(nameAt(search, 1), QStringLiteral("beta.mp4"));
    QCOMPARE(nameAt(search, 2), QStringLiteral("Gamma.mp4"));
    QCOMPARE(
        search.data(search.index(0, 0), PlaylistSearch::kListRowRole).toInt(),
        1);
    search.sortBy(MediaList::ByName, false);
    QCOMPARE(nameAt(search, 0), QStringLiteral("Gamma.mp4"));
  }

  // Kept for the next time, per list: another key keeps its own.
  void theOrderIsKeptPerList() {
    QSettings().remove(QStringLiteral("listOrder"));
    PlaylistModel list;
    list.append({mediaUrl("b.mp4"), mediaUrl("a.mp4")});
    {
      PlaylistSearch search;
      search.setList(&list);
      search.setOrderKey(QStringLiteral("device"));
      search.sortBy(MediaList::ByName, true);
    }
    PlaylistSearch device;
    device.setList(&list);
    device.setOrderKey(QStringLiteral("device"));
    QVERIFY(device.ordered());
    QCOMPARE(nameAt(device, 0), QStringLiteral("a.mp4"));
    PlaylistSearch online;
    online.setList(&list);
    online.setOrderKey(QStringLiteral("online"));
    QVERIFY(!online.ordered());
    QCOMPARE(nameAt(online, 0), QStringLiteral("b.mp4"));
  }

  // "Newest first": the list's own order again, forgotten.
  void theListsOwnOrderComesBack() {
    QSettings().remove(QStringLiteral("listOrder"));
    PlaylistModel list;
    list.append({mediaUrl("b.mp4"), mediaUrl("a.mp4")});
    PlaylistSearch search;
    search.setList(&list);
    search.setOrderKey(QStringLiteral("history"));
    search.sortBy(MediaList::ByName, true);
    search.ownOrder();
    QVERIFY(!search.ordered());
    QCOMPARE(nameAt(search, 0), QStringLiteral("b.mp4"));
    PlaylistSearch again;
    again.setList(&list);
    again.setOrderKey(QStringLiteral("history"));
    QVERIFY(!again.ordered());
  }

  // What plays next follows the order shown, the whole list, the search
  // aside.
  void theOrderedSourcesAreTheWholeList() {
    QSettings().remove(QStringLiteral("listOrder"));
    PlaylistModel list;
    list.append({mediaUrl("c.mp4"), mediaUrl("a.mp4"), mediaUrl("b.mp4")});
    PlaylistSearch search;
    search.setList(&list);
    search.setOrderKey(QStringLiteral("device"));
    QCOMPARE(search.orderedSources(), list.sources());
    search.sortBy(MediaList::ByName, true);
    search.setText(QStringLiteral("c"));
    QCOMPARE(search.rowCount(), 1);
    QCOMPARE(
        search.orderedSources(),
        QList<QUrl>({mediaUrl("a.mp4"), mediaUrl("b.mp4"), mediaUrl("c.mp4")}));
  }
};

QTEST_MAIN(TestPlaylistSearch)
#include "tst_playlistsearch.moc"
