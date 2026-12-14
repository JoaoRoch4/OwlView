// SPDX-License-Identifier: BSD-3-Clause

#include <owl/external/qt/log/category.h>
#include <owl/external/qt/log/logger.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include "logfile.h"

// The app's log on disk (AutorTodo, 2026-11-28: "crie um arquivo de texto
// com log do app toda vez que for aberto com nível de severidade"): one
// file per run, a line per message with its time and severity, the newest
// runs kept, written off the thread that logs.
class TestLogFile : public QObject {
  Q_OBJECT

  QTemporaryDir dir_;

  static QStringList linesOf(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    return QString::fromUtf8(file.readAll())
        .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  }

 private slots:
  // A line says its severity, its category and the message, after the
  // time; a multi-line message stays one entry.
  void aLineSaysItsSeverity() {
    namespace qlog = owl::external::qt::log;
    using owl::log::Level;
    const QDateTime when(QDate(2026, 11, 28), QTime(10, 5, 7, 42));
    const auto record = [&when](Level level, const char* category,
                                const char* text) {
      return qlog::Record{.level = level,
                          .message = QString::fromUtf8(text),
                          .category = QString::fromUtf8(category),
                          .where = {},
                          .time = when};
    };
    QCOMPARE(
        owl::core::logfile::format(record(Level::kWarning, "media", "odd")),
        QStringLiteral("10:05:07.042 [WARN] media: odd"));
    QCOMPARE(owl::core::logfile::format(record(Level::kError, "media", "a\nb")),
             QStringLiteral("10:05:07.042 [ERROR] media: a\\nb"));
    QCOMPARE(owl::core::logfile::format(record(Level::kInfo, "", "hi")),
             QStringLiteral("10:05:07.042 [INFO] hi"));
    QCOMPARE(owl::core::logfile::severity(Level::kDebug),
             QStringLiteral("DEBUG"));
    QCOMPARE(owl::core::logfile::severity(Level::kTrace),
             QStringLiteral("TRACE"));
  }
  // The run's file name: its date and time, sorting by age.
  void aRunsFileIsNamedByItsStart() {
    const QDateTime when(QDate(2026, 11, 28), QTime(10, 5, 7));
    QCOMPARE(owl::core::logfile::fileName(when),
             QStringLiteral("app-20261128-100507.log"));
  }

  // The newest keep runs stay; older ones go; other files are left alone.
  void theNewestRunsAreKept() {
    QVERIFY(dir_.isValid());
    const QString folder = dir_.filePath(QStringLiteral("old"));
    QVERIFY(QDir().mkpath(folder));
    for (int day = 10; day < 16; ++day) {
      QFile file(folder + QStringLiteral("/app-202611%1-090000.log").arg(day));
      QVERIFY(file.open(QIODevice::WriteOnly));
    }
    QFile other(folder + QStringLiteral("/notes.txt"));
    QVERIFY(other.open(QIODevice::WriteOnly));
    other.close();
    owl::core::logfile::prune(folder, 3);
    const QStringList left = QDir(folder).entryList(QDir::Files, QDir::Name);
    QCOMPARE(left, (QStringList{QStringLiteral("app-20261113-090000.log"),
                                QStringLiteral("app-20261114-090000.log"),
                                QStringLiteral("app-20261115-090000.log"),
                                QStringLiteral("notes.txt")}));
  }

  // Installed, every message reaches this run's file with its severity,
  // from any thread, the earlier handler still called.
  void everyMessageReachesTheFile() {
    QVERIFY(dir_.isValid());
    // As main.cpp does before installing it.
    QCoreApplication::setApplicationName(QStringLiteral("Tested App"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.0.42"));
    const QString folder = dir_.filePath(QStringLiteral("logs"));
    QVERIFY(owl::core::logfile::install(folder, 5));
    const QString path = owl::core::logfile::path();
    QVERIFY(path.startsWith(folder));
    QVERIFY(QFileInfo(path).fileName().startsWith(QStringLiteral("app-")));
    // The file is a sink of the log (src/core/log/applog.h).
    namespace qlog = owl::external::qt::log;
    static constinit qlog::Category kTest("owl.test");
    static const qlog::Logger log(owl::log::Build::kRelease,
                                  qlog::Sink::of<&owl::core::logfile::write>());
    log.info(kTest, "started");
    log.warning(kTest, "careful");
    log.error(kTest, "broken");
    QThread* other =
        QThread::create([] { log.warning(kTest, "from another thread"); });
    other->start();
    QVERIFY(other->wait(5000));
    delete other;
    owl::core::logfile::flush();
    const QStringList lines = linesOf(path);
    QVERIFY2(lines.size() >= 4, qPrintable(lines.join(QLatin1Char('|'))));
    const auto has = [&lines](const QString& part) {
      for (const QString& line : lines) {
        if (line.contains(part)) return true;
      }
      return false;
    };
    QVERIFY(has(QStringLiteral("[INFO] owl.test: started")));
    QVERIFY(has(QStringLiteral("[WARN] owl.test: careful")));
    QVERIFY(has(QStringLiteral("[ERROR] owl.test: broken")));
    QVERIFY(has(QStringLiteral("[WARN] owl.test: from another thread")));
    // The file begins with the run's header: the app, its version.
    QVERIFY(lines.constFirst().contains(QStringLiteral("[INFO] owl.log:")));
    QVERIFY2(lines.constFirst().contains(QStringLiteral("Tested App 0.0.42")),
             qPrintable(lines.constFirst()));
    // A second install changes nothing.
    QVERIFY(!owl::core::logfile::install(dir_.filePath(QStringLiteral("other")),
                                         5));
    QCOMPARE(owl::core::logfile::path(), path);
  }
};

QTEST_GUILESS_MAIN(TestLogFile)
#include "tst_logfile.moc"
