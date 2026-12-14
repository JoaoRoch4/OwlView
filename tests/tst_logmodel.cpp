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

  void theMinimumLevelHidesTheLower() {
    Source source;
    source.add(Level::kDebug, QStringLiteral("owl.app"), QStringLiteral("d"));
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("i"));
    source.add(Level::kWarning, QStringLiteral("owl.app"), QStringLiteral("w"));
    source.add(Level::kError, QStringLiteral("owl.app"), QStringLiteral("e"));
    source.add(Level::kTrace, QStringLiteral("owl.app"), QStringLiteral("t"));
    LogModel model(&source.feed);
    QCOMPARE(model.rowCount(), 5);  // A trace line shows as Debug.
    QSignalSpy changed(&model, &LogModel::minimumLevelChanged);
    model.setMinimumLevel(LogModel::Warning);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(messageAt(model, 0), QStringLiteral("w"));
    QCOMPARE(messageAt(model, 1), QStringLiteral("e"));
    // A new Info line stays out while Warning is the minimum.
    source.add(Level::kInfo, QStringLiteral("owl.app"), QStringLiteral("i2"));
    source.add(Level::kError, QStringLiteral("owl.app"), QStringLiteral("e2"));
    QTRY_COMPARE(model.rowCount(), 3);
    QCOMPARE(messageAt(model, 2), QStringLiteral("e2"));
    model.setMinimumLevel(LogModel::Debug);
    QCOMPARE(model.rowCount(), 7);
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
    model.setMinimumLevel(LogModel::Error);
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
    model.setMinimumLevel(LogModel::Info);  // A rebuild keeps them out.
    QCOMPARE(model.rowCount(), 1);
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
