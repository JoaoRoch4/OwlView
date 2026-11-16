// SPDX-License-Identifier: BSD-3-Clause

#include <QStandardPaths>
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
};

QTEST_MAIN(TestPlaylistSearch)
#include "tst_playlistsearch.moc"
