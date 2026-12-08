// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include "mediadb.h"
#include "searchquery.h"
#include "tagscope.h"

using owl::library::search::SearchQuery;
using owl::library::search::TagScope;

namespace {

// A database with blonde on /m/a.jpg and red_hair on /m/b.jpg.
struct Fixture {
  QTemporaryDir dir;
  owl::library::database::MediaDb db{dir.path() + QStringLiteral("/media.db")};

  Fixture() {
    QVERIFY(db.putFileTags(QStringLiteral("/m/a.jpg"), 1,
                           {{QString(), QStringLiteral("blonde")}}));
    QVERIFY(db.putFileTags(QStringLiteral("/m/b.jpg"), 1,
                           {{QString(), QStringLiteral("red_hair")}}));
  }
};

// scope with paths read (its tags come away from the GUI thread).
bool readIn(TagScope& scope, const QStringList& paths) {
  scope.setPaths(paths);
  return QTest::qWaitFor([&scope] { return scope.ready(); });
}

}  // namespace

// The tags of a list's media, for the search inside it (the spec's "As
// outras barras": a drawer's list and the file browser).
class TestTagScope : public QObject {
  Q_OBJECT

 private slots:
  // A word that is a tag here, or an operator: by tags; else by the name.
  void wantsTagsOrOperators() {
    Fixture f;
    TagScope scope;
    QVERIFY(readIn(scope, {QStringLiteral("/m/a.jpg")}));
    QVERIFY(scope.wants(SearchQuery::parse(QStringLiteral("blonde"))));
    QVERIFY(scope.wants(SearchQuery::parse(QStringLiteral("-x"))));
    QVERIFY(scope.wants(SearchQuery::parse(QStringLiteral("~x ~y"))));
    QVERIFY(scope.wants(SearchQuery::parse(QStringLiteral("bl*"))));
    QVERIFY(scope.wants(SearchQuery::parse(QStringLiteral("character:x"))));
    // red_hair is a tag, but not of this scope's media.
    QVERIFY(!scope.wants(SearchQuery::parse(QStringLiteral("red_hair"))));
    QVERIFY(!scope.wants(SearchQuery::parse(QStringLiteral("my video"))));
  }

  void matchesByTitleOrTags() {
    Fixture f;
    TagScope scope;
    QVERIFY(readIn(scope,
                   {QStringLiteral("/m/a.jpg"), QStringLiteral("/m/b.jpg")}));
    const SearchQuery blonde = SearchQuery::parse(QStringLiteral("blonde"));
    QVERIFY(scope.matches(QStringLiteral("/m/a.jpg"), QStringLiteral("a.jpg"),
                          blonde, 1));
    QVERIFY(!scope.matches(QStringLiteral("/m/b.jpg"), QStringLiteral("b.jpg"),
                           blonde, 1));
    // By the title, with no tags.
    QVERIFY(scope.matches(QStringLiteral("/m/c.jpg"),
                          QStringLiteral("Blonde day.jpg"), blonde, 1));
    // Exclusions alone: everything but the excluded.
    const SearchQuery no_red = SearchQuery::parse(QStringLiteral("-red_hair"));
    QVERIFY(scope.matches(QStringLiteral("/m/a.jpg"), QStringLiteral("a.jpg"),
                          no_red, no_red.termCount()));
    QVERIFY(!scope.matches(QStringLiteral("/m/b.jpg"), QStringLiteral("b.jpg"),
                           no_red, no_red.termCount()));
  }

  // A content:// document has no path, so no tags: its name alone counts.
  void contentFolderStaysByName() {
    Fixture f;
    TagScope scope;
    QVERIFY(readIn(scope, {}));
    const SearchQuery blonde = SearchQuery::parse(QStringLiteral("blonde"));
    QVERIFY(!scope.wants(blonde));
    QVERIFY(scope.matches(QString(), QStringLiteral("blonde.mp4"), blonde, 1));
    QVERIFY(!scope.matches(QString(), QStringLiteral("other.mp4"), blonde, 1));
  }

  // New paths before the old ones' tags came: only the new ones' count.
  void newPathsWin() {
    Fixture f;
    TagScope scope;
    QSignalSpy changed(&scope, &TagScope::tagsChanged);
    scope.setPaths({QStringLiteral("/m/a.jpg")});
    QVERIFY(readIn(scope, {QStringLiteral("/m/b.jpg")}));
    QVERIFY(changed.count() >= 1);
    QVERIFY(scope.wants(SearchQuery::parse(QStringLiteral("red_hair"))));
    QTest::qWait(100);
    QVERIFY(!scope.wants(SearchQuery::parse(QStringLiteral("blonde"))));
  }

  // No database: no tags, at once.
  void noDatabaseNoTags() {
    TagScope scope;
    scope.setPaths({QStringLiteral("/m/a.jpg")});
    QVERIFY(scope.ready());
    QVERIFY(!scope.wants(SearchQuery::parse(QStringLiteral("blonde"))));
  }
};

QTEST_GUILESS_MAIN(TestTagScope)
#include "tst_tagscope.moc"
