// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QTest>
#include <QUrl>
#include <algorithm>

#include "homestream.h"

namespace {

QList<owl::library::home::HomeItem> media(
    int count, const QString& prefix = QStringLiteral("m")) {
  QList<owl::library::home::HomeItem> items;
  for (int n = 0; n < count; ++n) {
    owl::library::home::HomeItem item;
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
    owl::library::home::HomeStream stream;
    stream.setItems(media(50));
    QCOMPARE(stream.total(), 50);
    QCOMPARE(stream.rowCount({}), owl::library::home::HomeStream::kPage);
    QVERIFY(stream.hasMore());
    QSignalSpy inserted(&stream, &QAbstractItemModel::rowsInserted);
    stream.more();
    QCOMPARE(stream.rowCount({}), 2 * owl::library::home::HomeStream::kPage);
    stream.more();
    QCOMPARE(stream.rowCount({}), 50);
    QVERIFY(!stream.hasMore());
    stream.more();
    QCOMPARE(stream.rowCount({}), 50);
    QCOMPARE(inserted.count(), 2);  // Added, never reset.
    const auto item =
        stream.data(stream.index(30), owl::library::home::HomeStream::kItemRole)
            .value<owl::library::home::HomeItem>();
    QCOMPARE(item.name, QStringLiteral("m30"));
  }

  // What the player goes through (StagePager): no song, no link, and not only
  // the page shown.
  void viewableIsPicturesAndVideos() {
    owl::library::home::HomeStream stream;
    QList<owl::library::home::HomeItem> items = media(40);
    items[0].source = QUrl::fromLocalFile(QStringLiteral("/m/a.jpg"));
    items[1].source = QUrl::fromLocalFile(QStringLiteral("/m/b.mp3"));
    for (int n = 2; n < items.size(); ++n) {
      items[n].source = QUrl::fromLocalFile(QStringLiteral("/m/%1.mp4").arg(n));
    }
    stream.setItems(items);
    const QList<QUrl> viewable = stream.viewableSources();
    QCOMPARE(viewable.size(), 39);
    QCOMPARE(viewable.first(), items.at(0).source);
    QCOMPARE(viewable.at(1), items.at(2).source);
  }

  // The same entries in the same order: only the changed rows, the pages
  // shown kept (the view keeps its place).
  void sameOrderUpdatesInPlace() {
    owl::library::home::HomeStream stream;
    QList<owl::library::home::HomeItem> items = media(50);
    stream.setItems(items);
    stream.more();
    QSignalSpy reset(&stream, &QAbstractItemModel::modelReset);
    QSignalSpy changed(&stream, &QAbstractItemModel::dataChanged);
    items[3].duration_ms = 1000;
    items[49].duration_ms = 2000;  // Not shown yet (48 are): no signal.
    stream.setItems(items);
    QCOMPARE(reset.count(), 0);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(stream.rowCount({}), 2 * owl::library::home::HomeStream::kPage);
    stream.more();
    QCOMPARE(
        stream.data(stream.index(49), owl::library::home::HomeStream::kItemRole)
            .value<owl::library::home::HomeItem>()
            .duration_ms,
        2000);
  }

  // Another order: back to one page, from the top.
  // Facts learnt for a few sources: their rows made again in place, shown
  // or not, and a word only for those shown.
  void updateItemsChangesOnlyTheirRows() {
    owl::library::home::HomeStream stream;
    const QList<owl::library::home::HomeItem> items = media(50);
    stream.setItems(items);
    QSignalSpy reset(&stream, &QAbstractItemModel::modelReset);
    QSignalSpy changed(&stream, &QAbstractItemModel::dataChanged);
    stream.updateItems({items.at(3).source, items.at(40).source},
                       [](const owl::library::home::HomeItem& entry) {
                         owl::library::home::HomeItem next = entry;
                         next.chip = QStringLiteral("01:05");
                         return next;
                       });
    QCOMPARE(reset.count(), 0);
    QCOMPARE(changed.count(), 1);  // Row 40 is past the first page.
    QCOMPARE(changed.first().at(0).toModelIndex().row(), 3);
    const auto chip = [&stream](int row) {
      return stream
          .data(stream.index(row), owl::library::home::HomeStream::kItemRole)
          .value<owl::library::home::HomeItem>()
          .chip;
    };
    QCOMPARE(chip(3), QStringLiteral("01:05"));
    QCOMPARE(chip(4), items.at(4).chip);
    stream.more();
    QCOMPARE(chip(40), QStringLiteral("01:05"));
    // The same again: nothing changed, no word.
    stream.updateItems({items.at(3).source},
                       [](const owl::library::home::HomeItem& entry) {
                         owl::library::home::HomeItem next = entry;
                         next.chip = QStringLiteral("01:05");
                         return next;
                       });
    QCOMPARE(changed.count(), 1);
  }

  void anotherOrderStartsAgain() {
    owl::library::home::HomeStream stream;
    QList<owl::library::home::HomeItem> items = media(50);
    stream.setItems(items);
    stream.more();
    QSignalSpy reset(&stream, &QAbstractItemModel::modelReset);
    std::ranges::reverse(items);
    stream.setItems(items);
    QCOMPARE(reset.count(), 1);
    QCOMPARE(stream.rowCount({}), owl::library::home::HomeStream::kPage);
  }

  void foldersToo() {
    owl::library::home::HomeStream stream;
    QList<owl::library::home::HomeFolder> folders;
    for (int n = 0; n < 3; ++n) {
      owl::library::home::HomeFolder folder;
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
