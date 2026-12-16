// SPDX-License-Identifier: BSD-3-Clause

#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include "homefeed.h"
#include "tilelayout.h"
#include "tileviewmodes.h"
#include "viewmodes.h"

namespace {

using owl::presentation::ui::TileLayout;
using owl::presentation::ui::ViewModes;

QList<TileLayout::ViewMode> modesOf(const ViewModes& views) {
  QList<TileLayout::ViewMode> modes;
  for (const owl::presentation::ui::ViewOption& option : views.options()) {
    modes.append(option.mode);
  }
  return modes;
}

}  // namespace

class TestViewModes : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { QSettings().clear(); }

  // A drawer offers the four, named and drawn, and the masonry's columns
  // (2026-12-16: the masonry is the same everywhere).
  void tileOffersFour() {
    TileLayout layout;
    ViewModes* views = layout.views();
    QVERIFY(views != nullptr);
    QCOMPARE(modesOf(*views),
             (QList<TileLayout::ViewMode>{TileLayout::Masonry,
                                          TileLayout::Square,
                                          TileLayout::Double,
                                          TileLayout::List}));
    const QList<owl::presentation::ui::ViewOption> options = views->options();
    QCOMPARE(options[0].name, QStringLiteral("Masonry"));
    QCOMPARE(options[1].name, QStringLiteral("Square"));
    QCOMPARE(options[2].name, QStringLiteral("Double row"));
    QCOMPARE(options[3].name, QStringLiteral("List"));
    for (const owl::presentation::ui::ViewOption& option : options) {
      QVERIFY(!option.icon.isEmpty());
    }
    QCOMPARE(views->columnChoices(), (QList<int>{0, 1, 2, 3, 4}));
    QCOMPARE(views->columns(), 0);
    QCOMPARE(views->icon(), ViewModes::iconOf(TileLayout::Masonry));
  }

  void nextCycles() {
    TileLayout layout;
    ViewModes* views = layout.views();
    QSignalSpy changed(views, &ViewModes::modeChanged);
    const QList<TileLayout::ViewMode> expected{
        TileLayout::Square, TileLayout::Double, TileLayout::List,
        TileLayout::Masonry};
    for (const TileLayout::ViewMode mode : expected) {
      views->next();
      QCOMPARE(views->mode(), mode);
      QCOMPARE(layout.mode(), mode);
    }
    QCOMPARE(changed.count(), 4);
  }

  void chooseIgnoresUnoffered() {
    TileLayout layout;
    ViewModes* views = layout.views();
    views->choose(TileLayout::List);
    QCOMPARE(layout.mode(), TileLayout::List);
    views->choose(TileLayout::Single);
    QCOMPARE(layout.mode(), TileLayout::List);
    views->chooseColumns(7);  // Not offered.
    QCOMPARE(views->columns(), 0);
  }

  // A drawer's column count, kept with its mode for the next run.
  void drawerColumnsAreKept() {
    {
      TileLayout layout;
      layout.setSettingsKey(QStringLiteral("playlist"));
      QSignalSpy columns(layout.views(), &ViewModes::columnsChanged);
      layout.views()->chooseColumns(3);
      QCOMPARE(layout.columns(), 3);
      QCOMPARE(layout.views()->columns(), 3);
      QCOMPARE(columns.count(), 1);
    }
    TileLayout again;
    again.setSettingsKey(QStringLiteral("playlist"));
    QCOMPARE(again.columns(), 3);
    TileLayout other;
    other.setSettingsKey(QStringLiteral("browser"));
    QCOMPARE(other.columns(), 0);
  }

  // The home screen's: the four, and the masonry's columns, Auto to 4.
  void homeOffersColumns() {
    owl::library::home::HomeFeed feed;
    ViewModes* views = feed.views();
    QVERIFY(views != nullptr);
    QCOMPARE(modesOf(*views),
             (QList<TileLayout::ViewMode>{TileLayout::Masonry,
                                          TileLayout::Square,
                                          TileLayout::Double,
                                          TileLayout::List}));
    QCOMPARE(views->columnChoices(), (QList<int>{0, 1, 2, 3, 4}));
    QSignalSpy columns(views, &ViewModes::columnsChanged);
    QSignalSpy mode(views, &ViewModes::modeChanged);
    views->chooseColumns(2);
    QCOMPARE(feed.columns(), 2);
    QCOMPARE(views->columns(), 2);
    QCOMPARE(columns.count(), 1);
    views->chooseColumns(7);
    QCOMPARE(feed.columns(), 2);
    views->choose(TileLayout::Masonry);
    QCOMPARE(feed.view(), TileLayout::Masonry);
    QCOMPARE(mode.count(), 1);
    QCOMPARE(views->icon(), ViewModes::iconOf(TileLayout::Masonry));
  }
};

QTEST_MAIN(TestViewModes)
#include "tst_viewmodes.moc"
