// SPDX-License-Identifier: BSD-3-Clause

#include <QList>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QtLogging>

#include "debuglog.h"

namespace {

// What the handler before debuglog's got (the logcat's, in the app).
QStringList& earlier() {
  static QStringList lines;
  return lines;
}

bool again = false;  // The earlier handler logs once from within itself.

void earlierHandler(QtMsgType /*type*/, const QMessageLogContext& /*context*/,
                    const QString& text) {
  earlier().append(text);
  if (again) {
    again = false;
    qInfo("from within");
  }
}

QStringList textsOf(const QList<debuglog::Line>& lines) {
  QStringList texts;
  for (const debuglog::Line& line : lines) texts.append(line.text);
  return texts;
}

}  // namespace

// The debug app's log in memory (debuglog.h, the debug bridge's /debug/log,
// docs/superpowers/specs/2026-11-18-ponte-de-debug-design.md): the newest
// lines, numbered, while every line still reaches the handler before it.
class TestDebugLog : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    qInstallMessageHandler(earlierHandler);
    debuglog::install(3);
  }

  // Only the newest 3 are kept, numbered from 1; the earlier handler got
  // all of them.
  void keepsTheNewest() {
    const qint64 before = debuglog::last();
    earlier().clear();
    qInfo("one");
    qInfo("two");
    qWarning("three");
    qInfo("four");
    QCOMPARE(debuglog::last(), before + 4);
    QCOMPARE(textsOf(debuglog::since(0)),
             QStringList({"two", "three", "four"}));
    QCOMPARE(earlier(), QStringList({"one", "two", "three", "four"}));
  }

  // since gives what came after it, oldest first; nothing past the last.
  void sinceASequence() {
    const qint64 before = debuglog::last();
    qInfo("a");
    qInfo("b");
    const QList<debuglog::Line> after = debuglog::since(before + 1);
    QCOMPARE(textsOf(after), QStringList({"b"}));
    QCOMPARE(after.first().seq, before + 2);
    QVERIFY(debuglog::since(debuglog::last()).isEmpty());
    QVERIFY(debuglog::since(debuglog::last() + 100).isEmpty());
  }

  // Each line has its time, "HH:mm:ss.zzz".
  void linesHaveTheirTime() {
    qInfo("timed");
    const QList<debuglog::Line> lines = debuglog::since(debuglog::last() - 1);
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines.first().time.size(), 12);
    QCOMPARE(lines.first().time.at(2), QLatin1Char(':'));
    QCOMPARE(lines.first().time.at(8), QLatin1Char('.'));
  }

  // A handler that logs from within itself doesn't lock the log up. Qt
  // sends that inner line to its default handler (stderr) instead of
  // calling the installed one again, so only the outer is kept.
  void aHandlerLoggingDoesNotHang() {
    const qint64 before = debuglog::last();
    again = true;
    qInfo("outer");
    QVERIFY(!again);  // The earlier handler did log from within.
    QCOMPARE(textsOf(debuglog::since(before)), QStringList({"outer"}));
    qInfo("after");
    QCOMPARE(textsOf(debuglog::since(before)), QStringList({"outer", "after"}));
  }

  // Installing again changes nothing (the debug app's main() calls it once,
  // a test may call it twice).
  void installIsOnce() {
    debuglog::install(3);
    earlier().clear();
    qInfo("once");
    QCOMPARE(earlier(), QStringList({"once"}));
  }
};

QTEST_GUILESS_MAIN(TestDebugLog)
#include "tst_debuglog.moc"
