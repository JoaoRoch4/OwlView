// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include "mediadb.h"
#include "tagsuggestions.h"

using owl::library::search::TagHint;
using owl::library::search::TagSuggestions;

namespace {

// A database in dir with tags on the media at /m/<letter>.jpg.
struct Fixture {
  QTemporaryDir dir;
  owl::library::database::MediaDb db{dir.path() + QStringLiteral("/media.db")};

  // path tagged with each of names (general tags).
  void tag(const char* path, const QStringList& names) {
    QList<owl::library::post::PostTag> tags;
    for (const QString& name : names) tags.append({QString(), name});
    QVERIFY(db.putFileTags(QLatin1String(path), 1, tags));
  }
};

// The names hints holds, in order.
QStringList namesOf(const QList<TagHint>& hints) {
  QStringList names;
  for (const TagHint& hint : hints) names.append(hint.name);
  return names;
}

}  // namespace

// The tags the search bar suggests as a word is typed (the Image Board
// Helper's suggest.ts: 2 letters, 10 at most, the most used first).
class TestTagSuggestions : public QObject {
  Q_OBJECT

 private slots:
  void twoLettersAtLeast() {
    Fixture f;
    f.tag("/m/a.jpg", {QStringLiteral("blonde")});
    TagSuggestions hints;
    hints.setText(QStringLiteral("b"));
    QTest::qWait(TagSuggestions::kDelayMs * 2);
    QVERIFY(hints.hints().isEmpty());
    hints.setText(QStringLiteral("bl"));
    QTRY_COMPARE(namesOf(hints.hints()), QStringList({"blonde"}));
    // Back to one letter: none at once.
    hints.setText(QStringLiteral("red b"));
    QVERIFY(hints.hints().isEmpty());
  }

  void atMostTen() {
    Fixture f;
    QStringList many;
    for (int n = 0; n < 12; ++n) many.append(QStringLiteral("tag%1").arg(n));
    f.tag("/m/a.jpg", many);
    f.tag("/m/b.jpg", {QStringLiteral("tag5")});
    TagSuggestions hints;
    hints.setText(QStringLiteral("ta"));
    QTRY_COMPARE(hints.hints().size(), TagSuggestions::kMaxHints);
    // The most used first.
    QCOMPARE(hints.hints().first(), (TagHint{"tag5", QString(), 2}));
  }

  // Within a drawer's list, its media alone count.
  void scopedCountsOnlyTheScope() {
    Fixture f;
    f.tag("/m/a.jpg", {QStringLiteral("blue_eyes")});
    f.tag("/m/b.jpg", {QStringLiteral("blonde")});
    f.tag("/m/c.jpg", {QStringLiteral("blue_eyes")});
    TagSuggestions whole;
    whole.setText(QStringLiteral("blu"));
    QTRY_COMPARE(whole.hints(), QList<TagHint>({{"blue_eyes", QString(), 2}}));
    TagSuggestions list;
    list.setScope({QStringLiteral("/m/a.jpg"), QStringLiteral("/m/b.jpg")});
    list.setText(QStringLiteral("bl"));
    QTRY_COMPARE(list.hints(), QList<TagHint>({{"blonde", QString(), 1},
                                               {"blue_eyes", QString(), 1}}));
    // The next word looks in the scope's tags kept.
    list.setText(QStringLiteral("blu"));
    QTRY_COMPARE(list.hints(), QList<TagHint>({{"blue_eyes", QString(), 1}}));
  }

  // A drawer's list with no files of its own (links alone) suggests
  // nothing, not the whole database's tags.
  void scopedWithNoFilesSuggestsNothing() {
    Fixture f;
    f.tag("/m/a.jpg", {QStringLiteral("blonde")});
    TagSuggestions list;
    list.setScoped(true);
    list.setText(QStringLiteral("bl"));
    QTest::qWait(TagSuggestions::kDelayMs * 2);
    QVERIFY(list.hints().isEmpty());
    list.setScope({QStringLiteral("/m/a.jpg")});
    QTRY_COMPARE(namesOf(list.hints()), QStringList({"blonde"}));
  }

  // Typed fast: only the last word's tags ever show.
  void aStaleAnswerIsDropped() {
    Fixture f;
    f.tag("/m/a.jpg", {QStringLiteral("blonde")});
    f.tag("/m/b.jpg", {QStringLiteral("red_hair")});
    TagSuggestions hints;
    QSignalSpy changed(&hints, &TagSuggestions::hintsChanged);
    hints.setText(QStringLiteral("bl"));
    hints.setText(QStringLiteral("re"));
    QTRY_COMPARE(namesOf(hints.hints()), QStringList({"red_hair"}));
    QTest::qWait(TagSuggestions::kDelayMs * 2);
    QCOMPARE(changed.count(), 1);
    // Asked, then another word before the answer is shown: never shown.
    hints.setText(QStringLiteral("bl"));
    QTRY_COMPARE(namesOf(hints.hints()), QStringList({"blonde"}));
    hints.setText(QStringLiteral("x"));
    QTest::qWait(TagSuggestions::kDelayMs * 2);
    QVERIFY(hints.hints().isEmpty());
  }

  void pickReplacesTheWord() {
    Fixture f;
    f.tag("/m/a.jpg", {QStringLiteral("blue_eyes")});
    TagSuggestions hints;
    hints.setText(QStringLiteral("blonde -blu"));
    QTRY_COMPARE(hints.hints().size(), 1);
    QCOMPARE(hints.pick(0), QStringLiteral("blonde -blue_eyes "));
    QCOMPARE(hints.pick(5), QStringLiteral("blonde -blu"));
  }
};

QTEST_GUILESS_MAIN(TestTagSuggestions)
#include "tst_tagsuggestions.moc"
