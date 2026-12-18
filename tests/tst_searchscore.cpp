// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QStringList>
#include <QTest>

#include "searchscore.h"

using owl::library::database::MediaDb;
using owl::library::search::SearchQuery;

namespace {

// A medium titled title, with tags ("ns:name" or "name").
MediaDb::Candidate medium(const QString& title, const QStringList& tags,
                          qint64 modified = 0) {
  MediaDb::Candidate candidate;
  candidate.path = QStringLiteral("/m/") + title;
  candidate.title = title;
  candidate.modified = modified;
  for (const QString& tag : tags) {
    const qsizetype colon = tag.indexOf(QLatin1Char(':'));
    candidate.tags.append({colon > 0 ? tag.left(colon) : QString(),
                           colon > 0 ? tag.mid(colon + 1) : tag});
  }
  return candidate;
}

// The titles of what ranked() gives, in order.
QStringList order(const QList<MediaDb::Candidate>& candidates,
                  const QString& query, int minTerms = 1) {
  QStringList titles;
  for (const owl::library::search::Scored& each : owl::library::search::ranked(
           candidates, SearchQuery::parse(query), minTerms,
           [](const MediaDb::Candidate& a, const MediaDb::Candidate& b) {
             return a.modified > b.modified;  // The newest first.
           })) {
    titles.append(each.candidate.title);
  }
  return titles;
}

}  // namespace

// The points are how many terms a medium meets (the user's call), in C++.
class TestSearchScore : public QObject {
  Q_OBJECT

 private slots:
  void pointsCountTerms() {
    const MediaDb::Candidate candidate =
        medium(QStringLiteral("beach.jpg"),
               {QStringLiteral("blonde"), QStringLiteral("smile"),
                QStringLiteral("creator:fulano")});
    QCOMPARE(owl::library::search::pointsOf(
                 candidate, SearchQuery::parse(QStringLiteral(
                                "blonde smile creator:fulano red_hair"))),
             3);
    // The title, any case; a prefix; a namespace not the tag's.
    QCOMPARE(owl::library::search::pointsOf(
                 candidate, SearchQuery::parse(
                                QStringLiteral("BEACH smi* series:fulano"))),
             2);
  }

  void orGroupCountsOnce() {
    const MediaDb::Candidate candidate =
        medium(QStringLiteral("a.jpg"),
               {QStringLiteral("blue_eyes"), QStringLiteral("green_eyes")});
    QCOMPARE(owl::library::search::pointsOf(
                 candidate,
                 SearchQuery::parse(QStringLiteral("~blue_eyes ~green_eyes"))),
             1);
  }

  // One point by the title comes before three by the tags.
  void titleGroupFirst() {
    QCOMPARE(order({medium(QStringLiteral("a.jpg"),
                           {QStringLiteral("x"), QStringLiteral("y"),
                            QStringLiteral("z")}),
                    medium(QStringLiteral("x.jpg"), {})},
                   QStringLiteral("x y z")),
             QStringList({QStringLiteral("x.jpg"), QStringLiteral("a.jpg")}));
  }

  void morePointsFirst() {
    QCOMPARE(order({medium(QStringLiteral("1.jpg"), {QStringLiteral("x")}, 9),
                    medium(QStringLiteral("2.jpg"),
                           {QStringLiteral("x"), QStringLiteral("y")}, 1)},
                   QStringLiteral("x y")),
             QStringList({QStringLiteral("2.jpg"), QStringLiteral("1.jpg")}));
  }

  void tiebreakDecidesEquals() {
    QCOMPARE(
        order({medium(QStringLiteral("old.jpg"), {QStringLiteral("x")}, 1),
               medium(QStringLiteral("new.jpg"), {QStringLiteral("x")}, 9)},
              QStringLiteral("x")),
        QStringList({QStringLiteral("new.jpg"), QStringLiteral("old.jpg")}));
  }

  void minTermsFilters() {
    const QList<MediaDb::Candidate> both = {
        medium(QStringLiteral("1.jpg"), {QStringLiteral("x")}),
        medium(QStringLiteral("2.jpg"),
               {QStringLiteral("x"), QStringLiteral("y")})};
    QCOMPARE(order(both, QStringLiteral("x y"), 2),
             QStringList({QStringLiteral("2.jpg")}));
    // None meets nothing: a minimum of 0 is 1.
    QCOMPARE(
        order({medium(QStringLiteral("3.jpg"), {})}, QStringLiteral("x"), 0),
        QStringList());
  }

  // A `-` term excludes by a tag (its namespace too) and, with no
  // namespace, by a piece of the title (the user, 2026-12-18: "-car não
  // pode aparecer mesmo no modo apenas um termo").
  void excludesByTagsAndTitle() {
    const MediaDb::Candidate tagged =
        medium(QStringLiteral("short.jpg"),
               {QStringLiteral("short_hair"), QStringLiteral("character:ann")});
    QVERIFY(owl::library::search::excludes(
        tagged, SearchQuery::parse(QStringLiteral("x -short_hair"))));
    QVERIFY(owl::library::search::excludes(
        tagged, SearchQuery::parse(QStringLiteral("-character:an*"))));
    QVERIFY(owl::library::search::excludes(
        tagged, SearchQuery::parse(QStringLiteral("-short"))));
    QVERIFY(!owl::library::search::excludes(
        tagged, SearchQuery::parse(QStringLiteral("-long"))));
    // A namespace's term never meets a title.
    QVERIFY(!owl::library::search::excludes(
        medium(QStringLiteral("ann.jpg"), {}),
        SearchQuery::parse(QStringLiteral("-character:ann"))));
    QVERIFY(!owl::library::search::excludes(
        tagged, SearchQuery::parse(QStringLiteral("-creator:ann"))));
  }
};

QTEST_GUILESS_MAIN(TestSearchScore)
#include "tst_searchscore.moc"
