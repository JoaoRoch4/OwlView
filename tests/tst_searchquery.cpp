// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>

#include "searchquery.h"

using owl::library::search::SearchQuery;
using owl::library::search::Term;
using owl::library::search::Typed;

// The search bar's text read into terms, as the Image Board Helper's bar
// reads it (docs/superpowers/specs/2026-12-08-pesquisa-por-tags-design.md).
class TestSearchQuery : public QObject {
  Q_OBJECT

 private slots:
  void plainTerms() {
    const SearchQuery query =
        SearchQuery::parse(QStringLiteral("  blonde   blue_eyes "));
    QCOMPARE(query.plain, QList<Term>({{{}, QStringLiteral("blonde")},
                                       {{}, QStringLiteral("blue_eyes")}}));
    QVERIFY(query.excluded.isEmpty());
    QCOMPARE(query.termCount(), 2);
  }

  void exclusion() {
    const SearchQuery query =
        SearchQuery::parse(QStringLiteral("blonde -short_hair"));
    QCOMPARE(query.excluded, QList<Term>({{{}, QStringLiteral("short_hair")}}));
    QCOMPARE(query.termCount(), 1);
  }

  // The `~` words are one term together, met by any.
  void orGroupIsOneTerm() {
    const SearchQuery query = SearchQuery::parse(QStringLiteral("~a ~b c"));
    QCOMPARE(query.anyOf.size(), 2);
    QCOMPARE(query.termCount(), 2);
  }

  void namespaceIsApart() {
    const SearchQuery query =
        SearchQuery::parse(QStringLiteral("creator:fulano re:zero"));
    QCOMPARE(query.plain,
             QList<Term>({{QStringLiteral("creator"), QStringLiteral("fulano")},
                          {{}, QStringLiteral("re:zero")}}));
  }

  void trailingStarIsPrefix() {
    const SearchQuery query = SearchQuery::parse(QStringLiteral("blu* -x*"));
    QCOMPARE(query.plain, QList<Term>({{{}, QStringLiteral("blu"), true}}));
    QCOMPARE(query.excluded, QList<Term>({{{}, QStringLiteral("x"), true}}));
  }

  void caseIsFolded() {
    QCOMPARE(SearchQuery::parse(QStringLiteral("Blue_Eyes")).plain,
             QList<Term>({{{}, QStringLiteral("blue_eyes")}}));
  }

  // Exclusions alone, spaces alone, or a lone operator look for nothing:
  // the list stays as it was.
  void onlyExclusionsIsNoSearch() {
    for (const char* text : {"-short_hair", "   ", "", "- ~ *"}) {
      QVERIFY2(!SearchQuery::parse(QLatin1String(text)).isSearch(), text);
    }
    QVERIFY(SearchQuery::parse(QStringLiteral("~a")).isSearch());
  }

  void typedWordKeepsPrefix() {
    QCOMPARE(owl::library::search::typedWord(QStringLiteral("blonde ~blu*")),
             (Typed{QStringLiteral("blu"), QStringLiteral("~")}));
    QCOMPARE(owl::library::search::typedWord(QStringLiteral("blonde ")),
             Typed{});
  }

  // Tags tapped in the info window (2026-12-24): a term each, once.
  void textForTagsIsATermEach() {
    const QString text = owl::library::search::textForTags(
        {QStringLiteral("creator:some_artist"), QStringLiteral("long hair"),
         QStringLiteral("solo"), QString(), QStringLiteral("solo")});
    QCOMPARE(text, QStringLiteral("creator:some_artist long_hair solo"));
    const SearchQuery query = SearchQuery::parse(text);
    QCOMPARE(query.plain.size(), 3);
    QCOMPARE(query.plain.at(0).ns, QStringLiteral("creator"));
    QCOMPARE(query.plain.at(1).name, QStringLiteral("long_hair"));
  }

  void replaceTypedWord() {
    QCOMPARE(owl::library::search::replaceTypedWord(
                 QStringLiteral("blonde ~blu"), QStringLiteral("blue_eyes")),
             QStringLiteral("blonde ~blue_eyes "));
    QCOMPARE(owl::library::search::replaceTypedWord(
                 QStringLiteral("-sh"), QStringLiteral("short_hair")),
             QStringLiteral("-short_hair "));
  }
};

QTEST_GUILESS_MAIN(TestSearchQuery)
#include "tst_searchquery.moc"
