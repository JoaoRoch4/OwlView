// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include "logexport.h"

// The log handed to the user as one file (src/core/logexport.h).
namespace {

const QDateTime kNow(QDate(2026, 12, 22), QTime(10, 5, 7));

QByteArray contents(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

}  // namespace

class TestLogExport : public QObject {
  Q_OBJECT

 private slots:
  void theRunAndAndroidsLinesInOneFile() {
    const QTemporaryDir dir;
    const QString run = dir.filePath(QStringLiteral("app.log"));
    QByteArray lines;
    for (int i = 0; i < 20000; ++i) {
      lines += "line " + QByteArray::number(i) + '\n';
    }
    QFile file(run);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(lines);
    file.close();
    const auto path = owl::core::logexport::write(
        dir.filePath(QStringLiteral("new/Download")), run, "W/Tag: one\n",
        kNow);
    QVERIFY(path.has_value());
    QVERIFY(path->endsWith(QStringLiteral("/OwlView-log-20261222-100507.txt")));
    QCOMPARE(contents(*path), lines + "\n---- logcat ----\nW/Tag: one\n");
  }

  void aRunWithNoFileSaysSo() {
    const QTemporaryDir dir;
    const auto path =
        owl::core::logexport::write(dir.path(), QString(), {}, kNow);
    QVERIFY(path.has_value());
    QVERIFY(contents(*path).contains("the log is off"));
    QVERIFY(!contents(*path).contains("logcat"));
  }

  void aFolderThatCantBeMadeIsAnError() {
    const QTemporaryDir dir;
    QFile file(dir.filePath(QStringLiteral("taken")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(!owl::core::logexport::write(file.fileName() + "/x", {}, {}, kNow));
  }
};

QTEST_GUILESS_MAIN(TestLogExport)
#include "tst_logexport.moc"
