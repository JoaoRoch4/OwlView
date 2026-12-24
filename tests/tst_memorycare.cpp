// SPDX-License-Identifier: BSD-3-Clause

#include <owl/serial/serial.h>

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QStringList>
#include <QTest>

#include "memorycare.h"
#include "memorydump.h"

// MemoryCare gives memory back off the GUI thread (the user, 2026-12-14:
// "Da pra otimizar esse memory care com a stl"): the heap's pages and the
// virtual memory's dump go on its owl::async::Worker, and each release
// leaves a dump in its folder ("criar um dump de memoria virtual em bin
// com o reflect").
using owl::presentation::ui::MemoryCare;

class TestMemoryCare : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Only the dumps' own folder is emptied (an empty path would be the
  // current folder, which removeRecursively() would delete).
  void init() {
    const QString folder = MemoryCare::dumpFolder();
    QVERIFY2(folder.endsWith(QStringLiteral("/memory")), qPrintable(folder));
    QDir(folder).removeRecursively();
  }

  void aReleaseLeavesADump() {
    MemoryCare care;
    care.release(nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(
        !QDir(MemoryCare::dumpFolder())
             .entryList({QStringLiteral("*.bin")}, QDir::Files)
             .isEmpty(),
        10000);
    care.flush();
    const QStringList files =
        QDir(MemoryCare::dumpFolder())
            .entryList({QStringLiteral("*.bin")}, QDir::Files);
    QCOMPARE(files.size(), 1);
    const auto dump = owl::serial::load<owl::core::memorydump::Dump>(
        QFile::encodeName(
            QDir(MemoryCare::dumpFolder()).filePath(files.first()))
            .toStdString());
    QVERIFY(dump.has_value());
    QCOMPARE(dump->reason, std::string("closed"));
    QVERIFY(!dump->regions.empty());
  }

  // Settings' button (the user's AutorTodo: "botão de limpar a memória no
  // app"): at once, and it says how much the app holds.
  void askedForItSaysWhatCameOfIt() {
    MemoryCare care;
    QSignalSpy freed(&care, &MemoryCare::freed);
    care.freeNow(nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(freed.count(), 1, 10000);
    QVERIFY(freed.first().at(0).toInt() > 0);
    QVERIFY(freed.first().at(1).toInt() > 0);
  }

  void itsWorkRunsOffTheGuiThread() {
    MemoryCare care;
    care.release(nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(care.releases() == 1, 10000);
    care.flush();
    QVERIFY(care.releasedOffTheGuiThread());
  }
};

QTEST_MAIN(TestMemoryCare)
#include "tst_memorycare.moc"
