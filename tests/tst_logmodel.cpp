// SPDX-License-Identifier: BSD-3-Clause

#include <owl/external/qt/log/logger.h>
#include <owl/external/qt/log/ring.h>
#include <owl/log/level.h>

#include <QDateTime>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <memory>

#include "logmodel.h"
#include "ringfeed.h"

// The log window's list (docs/superpowers/specs/2026-12-14-janela-de-log-
// design.md, §5): the ring's lines, brought to the GUI thread in batches,
// filtered by how much they matter, by text and by category.
namespace {

namespace qlog = owl::external::qt::log;
using owl::core::applog::RingFeed;
using owl::presentation::logwindow::LogModel;
using Level = owl::log::Level;

qlog::Record record(Level level, const QString& category,
                    const QString& message) {
  qlog::Record line;
  line.level = level;
  line.category = category;
  line.message = message;
  line.time = QDateTime::currentDateTime();
  return line;
}

/** A ring of the app's size and the feed that tells the models. */
struct Source {
  qlog::Ring ring{2000};
  RingFeed feed{ring};

  void add(Level level, const QString& category, const QString& message) {
    ring.add(record(level, category, message));
  }
};

QString messageAt(const LogModel& model, int row) {
  return model.data(model.index(row), LogModel::MessageRole).toString();
}

}  // namespace

class TestLogModel : public QObject {
  Q_OBJECT

 private slots:
  // The window closed: no row is made; open again, all of them at once.
  void aClosedWindowReadsNothing() {
    Source source;
    LogModel model(&source.feed);
    model.setActive(false);
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("one"));
    QTest::qWait(200);
    QCOMPARE(model.rowCount(), 0);
    model.setActive(true);
    QCOMPARE(model.rowCount(), 1);
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("two"));
    QTRY_COMPARE(model.rowCount(), 2);
  }

  void theRolesAreTyped() {
    Source source;
    source.add(Level::kWarning, QStringLiteral("owl.media"),
               QStringLiteral("thumbs: slow"));
    const LogModel model(&source.feed);
    QCOMPARE(model.rowCount(), 1);
    const QModelIndex row = model.index(0);
    QCOMPARE(model.data(row, LogModel::SeqRole).toLongLong(), 1);
    QCOMPARE(model.data(row, LogModel::LevelRole).toInt(),
             static_cast<int>(LogModel::Warning));
    QCOMPARE(model.data(row, LogModel::CategoryRole).toString(),
             QStringLiteral("owl.media"));
    QCOMPARE(model.data(row, LogModel::MessageRole).toString(),
             QStringLiteral("thumbs: slow"));
    QCOMPARE(model.data(row, LogModel::TimeRole).toString().size(),
             12);  // HH:mm:ss.zzz
    const auto roles = model.roleNames();
    for (const char* name : {"seq", "time", "level", "category", "message"}) {
      QVERIFY2(roles.values().contains(QByteArray(name)), name);
    }
  }

  // A batch of 5000 lines (the review's focus: thousands in seconds with
  // the window open) arrives whole and in order, as much as the ring keeps.
  void aBatchArrivesInOrderUpToTheRing() {
    Source source;
    const LogModel model(&source.feed);
    for (int i = 0; i < 5000; ++i) {
      source.add(Level::kInfo, QStringLiteral("owl.app"),
                 QStringLiteral("line %1").arg(i));
    }
    QTRY_COMPARE(model.rowCount(), 2000);
    QCOMPARE(messageAt(model, 0), QStringLiteral("line 3000"));
    QCOMPARE(messageAt(model, 1999), QStringLiteral("line 4999"));
    qint64 last = 0;
    for (int row = 0; row < model.rowCount(); ++row) {
      const qint64 seq =
          model.data(model.index(row), LogModel::SeqRole).toLongLong();
      QVERIFY(seq > last);
      last = seq;
    }
    // More lines keep the count at the ring's size, the newest last.
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("next"));
    QTRY_COMPARE(messageAt(model, 1999), QStringLiteral("next"));
    QCOMPARE(model.rowCount(), 2000);
  }

  void eachLevelShowsOnItsOwn() {
    Source source;
    source.add(Level::kDebug, QStringLiteral("owl.app"), QStringLiteral("d"));
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("i"));
    source.add(Level::kWarning, QStringLiteral("owl.app"), QStringLiteral("w"));
    source.add(Level::kError, QStringLiteral("owl.app"), QStringLiteral("e"));
    source.add(Level::kTrace, QStringLiteral("owl.app"), QStringLiteral("t"));
    LogModel model(&source.feed);
    QCOMPARE(model.rowCount(), 5);          // A trace line shows as Debug.
    QCOMPARE(model.shownLevels(), 0b1111);  // Every level shows at first.
    // One tab, a box per level (the user, 2026-12-14: "Em vez de ser abas
    // coloca uma só aba e chekbox pra verbosidade"): each level shows or
    // hides on its own.
    QSignalSpy changed(&model, &LogModel::shownLevelsChanged);
    model.setLevelShown(LogModel::Info, false);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(model.rowCount(), 4);
    QCOMPARE(messageAt(model, 0), QStringLiteral("d"));
    QCOMPARE(messageAt(model, 1), QStringLiteral("w"));
    model.setLevelShown(LogModel::Info, false);  // No change: no signal.
    QCOMPARE(changed.count(), 1);
    model.setLevelShown(LogModel::Debug, false);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(messageAt(model, 0), QStringLiteral("w"));
    QCOMPARE(messageAt(model, 1), QStringLiteral("e"));
    // A new Info line stays out while Info is unchecked.
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("i2"));
    source.add(Level::kError, QStringLiteral("owl.app"), QStringLiteral("e2"));
    QTRY_COMPARE(model.rowCount(), 3);
    QCOMPARE(messageAt(model, 2), QStringLiteral("e2"));
    // Info back, Warning out: the levels need not be next to each other.
    model.setLevelShown(LogModel::Info, true);
    model.setLevelShown(LogModel::Warning, false);
    QCOMPARE(model.shownLevels(), 0b1010);
    QCOMPARE(model.rowCount(), 4);
    QCOMPARE(messageAt(model, 0), QStringLiteral("i"));
    QCOMPARE(messageAt(model, 1), QStringLiteral("e"));
    QCOMPARE(messageAt(model, 2), QStringLiteral("i2"));
  }

  // The boxes are the log's verbosity too (the user, 2026-12-14: "tira
  // aquela escolha nos configs deixa só no modal"): the window opens with
  // the levels from the saved one checked, and the log keeps from the
  // lowest checked; none checked is off.
  void theBoxesAreTheLogsLevel() {
    Source source;
    LogModel model(&source.feed);
    model.showFrom(QStringLiteral("warning"));
    QCOMPARE(model.shownLevels(), 0b1100);
    QCOMPARE(model.keptLevel(), QStringLiteral("warning"));
    model.setLevelShown(LogModel::Debug, true);
    QCOMPARE(model.keptLevel(), QStringLiteral("debug"));
    model.showFrom(QStringLiteral("off"));
    QCOMPARE(model.shownLevels(), 0);
    QCOMPARE(model.keptLevel(), QStringLiteral("off"));
    model.showFrom(QStringLiteral("loud"));  // Unknown: left as it was.
    QCOMPARE(model.shownLevels(), 0);
    model.showFrom(QStringLiteral("info"));
    QCOMPARE(model.shownLevels(), 0b1110);
    model.setLevelShown(LogModel::Info, false);
    model.setLevelShown(LogModel::Warning, false);
    model.setLevelShown(LogModel::Error, false);
    QCOMPARE(model.keptLevel(), QStringLiteral("off"));
  }

  void theTextFilterMatchesMessageOrCategoryInAnyCase() {
    Source source;
    source.add(Level::kInfo, QStringLiteral("owl.media"),
               QStringLiteral("thumbs: 3 pages"));
    source.add(Level::kInfo, QStringLiteral("owl.bridge"),
               QStringLiteral("GET /debug/state"));
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("hi"));
    LogModel model(&source.feed);
    model.setTextFilter(QStringLiteral("THUMBS"));
    QCOMPARE(model.rowCount(), 1);
    model.setTextFilter(QStringLiteral("bridge"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(messageAt(model, 0), QStringLiteral("GET /debug/state"));
    model.setTextFilter(QString());
    QCOMPARE(model.rowCount(), 3);
  }

  void theCategoryFilterKeepsOne() {
    Source source;
    source.add(Level::kInfo, QStringLiteral("owl.ibh"), QStringLiteral("a"));
    source.add(Level::kInfo, QStringLiteral("owl.agent"), QStringLiteral("b"));
    source.add(Level::kInfo, QStringLiteral("owl.ibh"), QStringLiteral("c"));
    LogModel model(&source.feed);
    model.setCategoryFilter(QStringLiteral("owl.ibh"));
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(messageAt(model, 1), QStringLiteral("c"));
  }

  // The IBH server's window (the user, 2026-12-16: "Crie uma janela de log
  // do script") filters by "owl.bridge" and shows the script's own lines,
  // "owl.bridge.ibh.script", too: a category takes in the ones under it,
  // as Qt's logging rules do. A name that only starts the same does not.
  void theCategoryFilterTakesInTheOnesUnderIt() {
    Source source;
    source.add(Level::kInfo, QStringLiteral("owl.bridge"), QStringLiteral("a"));
    source.add(Level::kInfo, QStringLiteral("owl.bridge.ibh.script"),
               QStringLiteral("b"));
    source.add(Level::kInfo, QStringLiteral("owl.bridgework"),
               QStringLiteral("c"));
    source.add(Level::kInfo, QStringLiteral("owl.media"), QStringLiteral("d"));
    LogModel model(&source.feed);
    model.setCategoryFilter(QStringLiteral("owl.bridge"));
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(messageAt(model, 0), QStringLiteral("a"));
    QCOMPARE(messageAt(model, 1), QStringLiteral("b"));
  }

  void followingIsKeptAndTold() {
    Source source;
    LogModel model(&source.feed);
    QVERIFY(model.following());
    QSignalSpy changed(&model, &LogModel::followingChanged);
    model.setFollowing(false);
    model.setFollowing(false);
    QVERIFY(!model.following());
    QCOMPARE(changed.count(), 1);
  }

  void copyShownHasTheShownLinesOnly() {
    Source source;
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("one"));
    source.add(Level::kError, QStringLiteral("owl.jobs"),
               QStringLiteral("two"));
    LogModel model(&source.feed);
    model.showFrom(QStringLiteral("error"));
    const QString copied = model.copyShown();
    QVERIFY(!copied.contains(QStringLiteral("one")));
    QVERIFY(copied.contains(QStringLiteral("owl.jobs")));
    QVERIFY(copied.contains(QStringLiteral("two")));
    QVERIFY(copied.contains(QStringLiteral("Error")));
    QCOMPARE(copied.count(QLatin1Char('\n')), 0);
  }

  void clearHidesWhatCameSoFar() {
    Source source;
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("old"));
    LogModel model(&source.feed);
    model.clear();
    QCOMPARE(model.rowCount(), 0);
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("new"));
    QTRY_COMPARE(model.rowCount(), 1);
    QCOMPARE(messageAt(model, 0), QStringLiteral("new"));
    model.setLevelShown(LogModel::Debug, false);  // A rebuild keeps them out.
    QCOMPARE(model.rowCount(), 1);
  }

  // The command box's arrows: up goes back through this run's commands,
  // down forward, and past the newest comes an empty box.
  void theArrowsWalkTheCommandsTyped() {
    Source source;
    LogModel model(&source.feed);
    QCOMPARE(model.previousCommand(), QString());
    model.run(QStringLiteral("help"));
    model.run(QStringLiteral("level warning"));
    model.run(QString());  // An empty line is not kept.
    QCOMPARE(model.previousCommand(), QStringLiteral("level warning"));
    QCOMPARE(model.previousCommand(), QStringLiteral("help"));
    QCOMPARE(model.previousCommand(), QStringLiteral("help"));  // The first.
    QCOMPARE(model.nextCommand(), QStringLiteral("level warning"));
    QCOMPARE(model.nextCommand(), QString());
    model.run(QStringLiteral("clear"));
    QCOMPARE(model.previousCommand(), QStringLiteral("clear"));
  }

  // A burst of lines (one each turn of the event loop, as a flood comes)
  // reaches the list in one insert, not one per line: each insert lays the
  // list out and draws it again (perf, 2026-12-14: ~170 frames a second).
  void aBurstComesInOneInsert() {
    Source source;
    LogModel model(&source.feed);
    QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
    for (int i = 0; i < 20; ++i) {
      source.add(Level::kInfo, QStringLiteral("owl.app"),
                 QStringLiteral("burst %1").arg(i));
      QCoreApplication::processEvents();
    }
    QTRY_COMPARE(model.rowCount(), 20);
    QVERIFY2(inserted.count() <= 2,
             qPrintable(QString::number(inserted.count())));
  }

  // Reading back (not following), the rows above stay where they are: new
  // lines go below, and the ring's oldest leave the list only once it
  // follows again. Removing them moved the text under a still finger.
  void whileReadingBackTheTopRowsStay() {
    Source source;
    for (int i = 0; i < 2000; ++i) {
      source.add(Level::kInfo, QStringLiteral("owl.app"),
                 QStringLiteral("line %1").arg(i));
    }
    LogModel model(&source.feed);
    QCOMPARE(model.rowCount(), 2000);
    model.setFollowing(false);
    QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
    for (int i = 2000; i < 2500; ++i) {
      source.add(Level::kInfo, QStringLiteral("owl.app"),
                 QStringLiteral("line %1").arg(i));
    }
    QTRY_COMPARE(model.rowCount(), 2500);
    QCOMPARE(removed.count(), 0);
    QCOMPARE(messageAt(model, 0), QStringLiteral("line 0"));
    QCOMPARE(messageAt(model, 2499), QStringLiteral("line 2499"));
    model.setFollowing(true);
    QCOMPARE(model.rowCount(), 2000);
    QCOMPARE(messageAt(model, 0), QStringLiteral("line 500"));
  }

  // Held lines stop at LogModel::kHeldLines: a long read back under a flood
  // keeps the newest, the oldest going.
  void heldLinesStopAtACap() {
    Source source;
    LogModel model(&source.feed);
    model.setFollowing(false);
    int next = 0;
    while (next < LogModel::kHeldLines + 3000) {
      for (int i = 0; i < 1000; ++i, ++next) {
        source.add(Level::kInfo, QStringLiteral("owl.app"),
                   QStringLiteral("line %1").arg(next));
      }
      const QString last = QStringLiteral("line %1").arg(next - 1);
      QTRY_COMPARE(messageAt(model, model.rowCount() - 1), last);
    }
    QCOMPARE(model.rowCount(), LogModel::kHeldLines);
  }

  void aGoneModelIsToldNothing() {
    Source source;
    auto model = std::make_unique<LogModel>(&source.feed);
    model.reset();
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("x"));
    QCoreApplication::processEvents();  // Nothing queued for it to crash on.
  }
};

QTEST_GUILESS_MAIN(TestLogModel)
#include "tst_logmodel.moc"
