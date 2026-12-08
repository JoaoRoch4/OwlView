// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "savedsearches.h"

using owl::library::search::SavedSearch;
using owl::library::search::SavedSearches;

class TestSavedSearches : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Every test starts with no saved state.
  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  // Only the last fifteen are kept, the newest first.
  void recentKeepsFifteen() {
    SavedSearches saved;
    for (int i = 0; i < 20; ++i) {
      saved.ran({QStringLiteral("tag%1").arg(i), {}, 1});
    }
    QCOMPARE(saved.recent().size(), SavedSearches::kRecent);
    QCOMPARE(saved.recent().first().text, QStringLiteral("tag19"));
    QCOMPARE(saved.recent().last().text, QStringLiteral("tag5"));
  }

  // Running one again moves it up, never twice in the list.
  void sameSearchMovesUp() {
    SavedSearches saved;
    saved.ran({QStringLiteral("cat"), {}, 1});
    saved.ran({QStringLiteral("dog"), QStringLiteral("video"), 1});
    saved.ran({QStringLiteral("  cat  "), {}, 1});
    QCOMPARE(saved.recent().size(), 2);
    QCOMPARE(saved.recent().first().text, QStringLiteral("cat"));
    QCOMPARE(saved.recent().last().kind, QStringLiteral("video"));
  }

  // The same text with other filters is another search.
  void filtersMakeAnother() {
    SavedSearches saved;
    saved.ran({QStringLiteral("cat"), {}, 1});
    saved.ran({QStringLiteral("cat"), QStringLiteral("gif"), 1});
    saved.ran({QStringLiteral("cat"), {}, 2});
    QCOMPARE(saved.recent().size(), 3);
  }

  // An empty bar with no filter looks for nothing: not kept.
  void emptyIsNotKept() {
    SavedSearches saved;
    QSignalSpy changed(&saved, &SavedSearches::changed);
    saved.ran({QStringLiteral("   "), {}, 1});
    saved.ran({{}, {}, 0});
    QVERIFY(saved.recent().isEmpty());
    QCOMPARE(changed.count(), 0);
    // A filter alone is a search.
    saved.ran({{}, QStringLiteral("video"), 1});
    QCOMPARE(saved.recent().size(), 1);
  }

  // A favourite comes back with another SavedSearches (a restart).
  void favoriteSurvivesRestart() {
    {
      SavedSearches saved;
      saved.ran({QStringLiteral("blue sky"), QStringLiteral("image"), 2});
      saved.toggleFavorite(
          {QStringLiteral("blue  sky"), QStringLiteral("image"), 2});
      QVERIFY(saved.isFavorite(
          {QStringLiteral("blue sky"), QStringLiteral("image"), 2}));
    }
    SavedSearches again;
    QCOMPARE(again.favorites().size(), 1);
    QCOMPARE(again.favorites().first().text, QStringLiteral("blue sky"));
    QCOMPARE(again.favorites().first().minTerms, 2);
    QCOMPARE(again.recent().size(), 1);
  }

  // ☆ again takes it out of the favourites.
  void toggleTwiceUnmarks() {
    SavedSearches saved;
    const SavedSearch cat{QStringLiteral("cat"), {}, 1};
    saved.toggleFavorite(cat);
    QVERIFY(saved.isFavorite(cat));
    saved.toggleFavorite(cat);
    QVERIFY(!saved.isFavorite(cat));
    QVERIFY(saved.favorites().isEmpty());
  }

  // ⌄ lists the favourites first, then the recent ones that aren't.
  void listedFavoritesFirst() {
    SavedSearches saved;
    saved.ran({QStringLiteral("a"), {}, 1});
    saved.ran({QStringLiteral("b"), {}, 1});
    saved.ran({QStringLiteral("c"), {}, 1});
    saved.toggleFavorite({QStringLiteral("a"), {}, 1});
    const QList<SavedSearch> listed = saved.listed();
    QCOMPARE(listed.size(), 3);
    QCOMPARE(listed.at(0).text, QStringLiteral("a"));
    QCOMPARE(listed.at(1).text, QStringLiteral("c"));
    QCOMPARE(listed.at(2).text, QStringLiteral("b"));
  }

  // The bar's search: ☆ can keep it only when it looks for anything, and is
  // lit while it is a favourite.
  void currentFollowsTheBar() {
    SavedSearches saved;
    QSignalSpy current(&saved, &SavedSearches::currentChanged);
    QVERIFY(!saved.currentKeepable());
    saved.setCurrent({QStringLiteral("cat"), {}, 1});
    QCOMPARE(current.count(), 1);
    QVERIFY(saved.currentKeepable());
    QVERIFY(!saved.currentFavorite());
    saved.toggleCurrent();
    QVERIFY(saved.currentFavorite());
    QCOMPARE(current.count(), 2);
    saved.ranCurrent();
    QCOMPARE(saved.recent().first().text, QStringLiteral("cat"));
  }
};

QTEST_MAIN(TestSavedSearches)
#include "tst_savedsearches.moc"
