// SPDX-License-Identifier: BSD-3-Clause

#include <QHash>
#include <QString>
#include <QTest>
#include <string>

#include "historylist.h"
#include "seedlists.h"

class TestSeedLists : public QObject {
  Q_OBJECT

 private slots:
  // Review focus 1: today's tabs become the history (files and links) and
  // the online list (links), newest first by when PositionBook noted them,
  // each once.
  void filesAndLinksSplitNewestFirst() {
    owl::library::playlist::SavedLibrary lib;
    lib.playlists.push_back({.name = "Playlist 1",
                             .entries = {{.source = "file:///m/a.mp4"},
                                         {.source = "https://x.test/v"},
                                         {.source = "file:///m/b.mp4"}}});
    lib.playlists.push_back(
        {.name = "Playlist 2", .entries = {{.source = "file:///m/a.mp4"}}});
    const QHash<QString, qint64> at{{QStringLiteral("file:///m/b.mp4"), 200},
                                    {QStringLiteral("https://x.test/v"), 100}};
    const owl::library::Seeds s = owl::library::seedsFrom(
        lib, [&](const QString& key) { return at.value(key); });
    QCOMPARE(s.history.size(), 3);  // a only once.
    QCOMPARE(s.history[0].source, std::string("file:///m/b.mp4"));
    QCOMPARE(s.history[0].seen_at, 200);
    QCOMPARE(s.history[1].source, std::string("https://x.test/v"));
    QCOMPARE(s.history[2].source, std::string("file:///m/a.mp4"));
    QCOMPARE(s.online.size(), 1);
    QCOMPARE(s.online[0].source, std::string("https://x.test/v"));
  }

  void keepsALinksTitleAndLength() {
    owl::library::playlist::SavedLibrary lib;
    lib.playlists.push_back(
        {.entries = {
             {.source = "https://x.test/v", .duration = 9000, .title = "T"}}});
    const owl::library::Seeds s =
        owl::library::seedsFrom(lib, [](const QString&) { return 0; });
    QCOMPARE(*s.online[0].title, std::string("T"));
    QCOMPARE(s.online[0].duration, 9000);
    QCOMPARE(*s.history[0].title, std::string("T"));
  }

  // Unknown times keep the tabs' order, after the known ones.
  void unknownTimesKeepTheirOrder() {
    owl::library::playlist::SavedLibrary lib;
    lib.playlists.push_back({.entries = {{.source = "file:///m/x.mp4"},
                                         {.source = "file:///m/y.mp4"},
                                         {.source = "file:///m/z.mp4"}}});
    const owl::library::Seeds s =
        owl::library::seedsFrom(lib, [](const QString& key) {
          return key.endsWith(QLatin1String("z.mp4")) ? 50 : 0;
        });
    QCOMPARE(s.history[0].source, std::string("file:///m/z.mp4"));
    QCOMPARE(s.history[1].source, std::string("file:///m/x.mp4"));
    QCOMPARE(s.history[2].source, std::string("file:///m/y.mp4"));
  }

  void theHistoryStopsAtItsLimit() {
    owl::library::playlist::SavedLibrary lib;
    owl::library::playlist::SavedPlaylist big;
    for (int i = 0; i < owl::library::HistoryList::kLimit + 20; ++i) {
      big.entries.push_back(
          {.source = "file:///m/" + std::to_string(i) + ".mp4"});
    }
    lib.playlists.push_back(big);
    const owl::library::Seeds s =
        owl::library::seedsFrom(lib, [](const QString&) { return 0; });
    QCOMPARE(s.history.size(), owl::library::HistoryList::kLimit);
  }
};

QTEST_MAIN(TestSeedLists)
#include "tst_seedlists.moc"
