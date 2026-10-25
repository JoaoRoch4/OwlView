// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QTest>
#include <algorithm>

#include "homestream.h"

namespace {

QList<HomeItem> media(int count, const QString& prefix = QStringLiteral("m")) {
  QList<HomeItem> items;
  for (int n = 0; n < count; ++n) {
    HomeItem item;
    item.source =
        QUrl::fromLocalFile(QStringLiteral("/s/%1%2.mp4").arg(prefix).arg(n));
    item.name = QStringLiteral("%1%2").arg(prefix).arg(n);
    items.append(item);
  }
  return items;
}

}  // namespace

class TestHomeStream : public QObject {
  Q_OBJECT

 private slots:
  // A page at first, then a page per more(), until all show.
  void pagesAsItIsScrolled() {
    HomeStream stream;
    stream.setItems(media(50));
    QCOMPARE(stream.total(), 50);
    QCOMPARE(stream.rowCount({}), HomeStream::kPage);
    QVERIFY(stream.hasMore());
    QSignalSpy inserted(&stream, &QAbstractItemModel::rowsInserted);
    stream.more();
    QCOMPARE(stream.rowCount({}), 2 * HomeStream::kPage);
    stream.more();
    QCOMPARE(stream.rowCount({}), 50);
    QVERIFY(!stream.hasMore());
    stream.more();
    QCOMPARE(stream.rowCount({}), 50);
    QCOMPARE(inserted.count(), 2);  // Added, never reset.
    const auto item =
        stream.data(stream.index(30), HomeStream::kItemRole).value<HomeItem>();
    QCOMPARE(item.name, QStringLiteral("m30"));
  }

  // The same entries in the same order: only the changed rows, the pages
  // shown kept (the view keeps its place).
  void sameOrderUpdatesInPlace() {
    HomeStream stream;
    QList<HomeItem> items = media(50);
    stream.setItems(items);
    stream.more();
    QSignalSpy reset(&stream, &QAbstractItemModel::modelReset);
    QSignalSpy changed(&stream, &QAbstractItemModel::dataChanged);
    items[3].duration_ms = 1000;
    items[49].duration_ms = 2000;  // Not shown yet (48 are): no signal.
    stream.setItems(items);
    QCOMPARE(reset.count(), 0);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(stream.rowCount({}), 2 * HomeStream::kPage);
    stream.more();
    QCOMPARE(stream.data(stream.index(49), HomeStream::kItemRole)
                 .value<HomeItem>()
                 .duration_ms,
             2000);
  }

  // Another order: back to one page, from the top.
  void anotherOrderStartsAgain() {
    HomeStream stream;
    QList<HomeItem> items = media(50);
    stream.setItems(items);
    stream.more();
    QSignalSpy reset(&stream, &QAbstractItemModel::modelReset);
    std::ranges::reverse(items);
    stream.setItems(items);
    QCOMPARE(reset.count(), 1);
    QCOMPARE(stream.rowCount({}), HomeStream::kPage);
  }

  void foldersToo() {
    HomeStream stream;
    QList<HomeFolder> folders;
    for (int n = 0; n < 3; ++n) {
      HomeFolder folder;
      folder.url = QUrl::fromLocalFile(QStringLiteral("/s/f%1").arg(n));
      folders.append(folder);
    }
    stream.setFolders(folders);
    QCOMPARE(stream.rowCount({}), 3);
    QVERIFY(!stream.hasMore());
    QCOMPARE(stream.shownSources().size(), 3);
  }
};

QTEST_MAIN(TestHomeStream)
#include "tst_homestream.moc"
