// SPDX-License-Identifier: BSD-3-Clause

#include <owl/serial/serial.h>

#include <QDir>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <string>

#include "memorydump.h"

// The process's virtual memory as MessagePack (the user, 2026-12-14: "criar
// um dump de memoria virtual em bin com o reflect"): /proc/self/smaps read
// into regions, written by owl::serial (reflect-cpp), the newest kept.
namespace {

namespace dump = owl::core::memorydump;

// Two regions as the kernel writes them: a library (its path after the
// inode, with a space in it) and an anonymous one.
const char* const kSmaps =
    "7f8d35000000-7f8d35100000 r-xp 00000000 08:01 1234       "
    "/data/app/lib owl.so\n"
    "Size:               1024 kB\n"
    "KernelPageSize:        4 kB\n"
    "Rss:                 512 kB\n"
    "Pss:                 256 kB\n"
    "Shared_Clean:        256 kB\n"
    "Private_Dirty:        12 kB\n"
    "Swap:                  0 kB\n"
    "VmFlags: rd ex mr mw me\n"
    "7f8d36000000-7f8d36200000 rw-p 00000000 00:00 0 \n"
    "Size:               2048 kB\n"
    "Rss:                2000 kB\n"
    "Pss:                2000 kB\n"
    "Private_Dirty:      2000 kB\n"
    "Swap:                 40 kB\n"
    "VmFlags: rd wr mr mw me ac\n";

dump::Dump sample(std::int64_t taken_ms) {
  dump::Dump out;
  out.taken_ms = taken_ms;
  out.reason = "test";
  out.rss_kb = 2512;
  out.regions = dump::parseSmaps(kSmaps);
  return out;
}

}  // namespace

class TestMemoryDump : public QObject {
  Q_OBJECT

 private slots:
  void smapsIsReadIntoRegions() {
    const auto regions = dump::parseSmaps(kSmaps);
    QCOMPARE(regions.size(), std::size_t{2});
    const dump::Region& lib = regions.at(0);
    QCOMPARE(lib.start, std::uint64_t{0x7f8d35000000});
    QCOMPARE(lib.end, std::uint64_t{0x7f8d35100000});
    QCOMPARE(lib.perms, std::string("r-xp"));
    QCOMPARE(lib.path, std::string("/data/app/lib owl.so"));
    QCOMPARE(lib.size_kb, std::uint64_t{1024});
    QCOMPARE(lib.rss_kb, std::uint64_t{512});
    QCOMPARE(lib.pss_kb, std::uint64_t{256});
    QCOMPARE(lib.private_dirty_kb, std::uint64_t{12});
    QCOMPARE(lib.swap_kb, std::uint64_t{0});
    const dump::Region& anon = regions.at(1);
    QCOMPARE(anon.perms, std::string("rw-p"));
    QCOMPARE(anon.path, std::string());
    QCOMPARE(anon.rss_kb, std::uint64_t{2000});
    QCOMPARE(anon.swap_kb, std::uint64_t{40});
  }

  void brokenLinesAreSkipped() {
    const auto regions = dump::parseSmaps(
        "nonsense\nRss: 5 kB\n"
        "1000-2000 r--p 00000000 00:00 0\nRss: x kB\nPss: 3 kB\n");
    QCOMPARE(regions.size(), std::size_t{1});
    QCOMPARE(regions.at(0).rss_kb, std::uint64_t{0});
    QCOMPARE(regions.at(0).pss_kb, std::uint64_t{3});
  }

  void theLargestComeFirst() {
    const auto top = dump::topByRss(sample(1), 1);
    QCOMPARE(top.size(), std::size_t{1});
    QCOMPARE(top.at(0).first, std::string("[anon]"));
    QCOMPARE(top.at(0).second, std::uint64_t{2000});
  }

  void aDumpComesBackFromItsFile() {
    QTemporaryDir dir;
    const dump::Dump written = sample(1765700000000);
    const QString file = dump::save(dir.path(), written);
    QVERIFY(file.endsWith(QStringLiteral("-test.bin")));
    const auto read = owl::serial::load<dump::Dump>(
        QDir::toNativeSeparators(file).toStdString());
    QVERIFY(read.has_value());
    QCOMPARE(*read, written);
  }

  void onlyTheNewestAreKept() {
    QTemporaryDir dir;
    QStringList names;
    for (int i = 0; i < dump::kKept + 2; ++i) {
      const dump::Dump one = sample(1765700000000 + i * 1000);
      names.append(dump::fileName(one));
      QVERIFY(!dump::save(dir.path(), one).isEmpty());
    }
    const QStringList files =
        QDir(dir.path())
            .entryList({QStringLiteral("*.bin")}, QDir::Files, QDir::Name);
    QCOMPARE(files, names.mid(2));  // The two oldest went.
  }

  void thisProcessCanBeTaken() {
    const dump::Dump now = dump::take("now");
    QVERIFY(now.taken_ms > 0);
    QCOMPARE(now.reason, std::string("now"));
    QVERIFY(now.rss_kb > 0);
    QVERIFY(now.regions.size() > 1);
  }
};

QTEST_GUILESS_MAIN(TestMemoryDump)
#include "tst_memorydump.moc"
