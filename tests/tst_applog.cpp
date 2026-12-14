// SPDX-License-Identifier: BSD-3-Clause

// The app's log (src/core/applog): owl-stl's Qt log with this run's file
// and the ring the log window and /debug/log read as its sinks; the level
// set by name, as Preferences::logLevel keeps it; Qt's own messages
// through the bridge.

#include <QFile>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include "applog.h"
#include "applogcalls.h"
#include "logfile.h"

namespace {

namespace applog = owl::core::applog;

QStringList lastTexts(qsizetype count) {
  QStringList texts;
  // The lines go through the log's own thread first.
  applog::AppLog::instance().flush();
  const auto lines = applog::AppLog::instance().ring().since(0);
  for (qsizetype i = qMax<qsizetype>(0, lines.size() - count); i < lines.size();
       ++i) {
    texts.append(lines.at(i).record.message);
  }
  return texts;
}

}  // namespace

class TestAppLog : public QObject {
  Q_OBJECT
  QTemporaryDir dir_;

 private slots:
  void aLineReachesTheFileAndTheRing() {
    QVERIFY(dir_.isValid());
    QVERIFY(owl::core::logfile::install(dir_.filePath(QStringLiteral("logs"))));
    applog::info(applog::kMedia, "thumbs: {} pages", 3);
    QCOMPARE(lastTexts(1), QStringList{QStringLiteral("thumbs: 3 pages")});
    QCOMPARE(applog::AppLog::instance().ring().since(0).last().record.category,
             QStringLiteral("owl.media"));
    owl::core::logfile::flush();
    QFile file(owl::core::logfile::path());
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY(QString::fromUtf8(file.readAll())
                .contains(QStringLiteral("[INFO] owl.media: thumbs: 3 pages")));
  }

  void theLevelIsSetByName() {
    applog::AppLog& log = applog::AppLog::instance();
    QVERIFY(log.setLevelName(QStringLiteral("warning")));
    QCOMPARE(log.levelName(), QStringLiteral("warning"));
    const qint64 before = log.ring().last();
    applog::info(applog::kCore, "hidden");
    log.flush();
    QCOMPARE(log.ring().last(), before);
    applog::warning(applog::kCore, "shown");
    QCOMPARE(lastTexts(1), QStringList{QStringLiteral("shown")});
    QVERIFY(!log.setLevelName(QStringLiteral("loud")));
    QCOMPARE(log.levelName(), QStringLiteral("warning"));
    QVERIFY(log.setLevelName(QStringLiteral("info")));
  }

  void qtsOwnMessagesComeThrough() {
    applog::AppLog::instance();
    qWarning("from qt itself");
    QCOMPARE(lastTexts(1), QStringList{QStringLiteral("from qt itself")});
  }
};

QTEST_GUILESS_MAIN(TestAppLog)
#include "tst_applog.moc"
