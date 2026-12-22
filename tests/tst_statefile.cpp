// SPDX-License-Identifier: BSD-3-Clause

// StateFile and statecodec.h: the app's lists written in MessagePack through
// owl::serial (the user, 2026-12-12: "Usa binario em vez de json"), as
// <name>.bin beside the old <name>.json, which is read once and never moved.

#include <owl/serial/serial.h>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTest>
#include <bit>
#include <chrono>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "statecodec.h"
#include "statefile.h"

namespace {

struct Saved {
  std::string name;
  std::vector<int> rows;
  bool operator==(const Saved&) const = default;
};

QString pathOf(const QString& name) {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         QLatin1Char('/') + name;
}

void put(const QString& name, const QByteArray& bytes) {
  QDir().mkpath(
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  QFile file(pathOf(name));
  QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
  QCOMPARE(file.write(bytes), bytes.size());
}

QByteArray bytesOf(const QString& name) {
  QFile file(pathOf(name));
  if (!file.open(QIODevice::ReadOnly)) return {};
  return file.readAll();
}

QByteArray binOf(const Saved& saved) {
  const std::vector<std::byte> bytes = owl::serial::toBytes(saved);
  return {std::bit_cast<const char*>(bytes.data()),
          static_cast<qsizetype>(bytes.size())};
}

std::optional<Saved> fromBin(const QByteArray& bytes) {
  auto read = owl::serial::fromBytes<Saved>(std::as_bytes(
      std::span(bytes.constData(), static_cast<std::size_t>(bytes.size()))));
  if (!read) return std::nullopt;
  return *read;
}

}  // namespace

class TestStateFile : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
  }

  void writesBinBesideJson() {
    const Saved state{"a", {1, 2}};
    {
      owl::core::StateFile file(QStringLiteral("x.json"));
      file.setSnapshot([state] { return owl::core::writeState(state); });
      file.markDirty();
      file.flushAndWait();
    }
    QVERIFY(QFile::exists(pathOf(QStringLiteral("x.bin"))));
    QCOMPARE(fromBin(bytesOf(QStringLiteral("x.bin"))), std::optional(state));
    QVERIFY(!QFile::exists(pathOf(QStringLiteral("x.json"))));
  }

  // The thumbnails' sweep removes an empty folder, and Android's "Clear cache"
  // any, with the app open.
  void makesItsFolderAgain() {
    const Saved state{"a", {1, 2}};
    owl::core::StateFile file(QStringLiteral("sub/x.json"));
    file.setSnapshot([state] { return owl::core::writeState(state); });
    QVERIFY(QDir().rmdir(pathOf(QStringLiteral("sub"))));
    file.markDirty();
    file.flushAndWait();
    QCOMPARE(fromBin(bytesOf(QStringLiteral("sub/x.bin"))),
             std::optional(state));
  }

  void legacyJsonReadOnce() {
    const QByteArray json = "{\"name\":\"a\",\"rows\":[1]}";
    put(QStringLiteral("x.json"), json);
    {
      owl::core::StateFile file(QStringLiteral("x.json"));
      QVERIFY(file.exists());
      QVERIFY(file.legacy());
      const std::optional<Saved> read = owl::core::readState<Saved>(file);
      QCOMPARE(read, std::optional(Saved{"a", {1}}));
      file.setSnapshot(
          [state = *read] { return owl::core::writeState(state); });
      file.markDirty();
      file.flushAndWait();
    }
    QVERIFY(QFile::exists(pathOf(QStringLiteral("x.bin"))));
    QCOMPARE(bytesOf(QStringLiteral("x.json")), json);
    owl::core::StateFile again(QStringLiteral("x.json"));
    QVERIFY(!again.legacy());
    QCOMPARE(owl::core::readState<Saved>(again),
             std::optional(Saved{"a", {1}}));
  }

  void binWinsOverJson() {
    put(QStringLiteral("x.bin"), binOf(Saved{"b", {}}));
    put(QStringLiteral("x.json"), "{\"name\":\"a\"}");
    owl::core::StateFile file(QStringLiteral("x.json"));
    QVERIFY(!file.legacy());
    QCOMPARE(owl::core::readState<Saved>(file), std::optional(Saved{"b", {}}));
  }

  void badBinDoesNotFallBackToJson() {
    const QByteArray json = "{\"name\":\"a\"}";
    put(QStringLiteral("x.bin"), "\xc1\xc1 not msgpack");
    put(QStringLiteral("x.json"), json);
    owl::core::StateFile file(QStringLiteral("x.json"));
    QCOMPARE(owl::core::readState<Saved>(file), std::nullopt);
    QVERIFY(QFile::exists(pathOf(QStringLiteral("x.bin.bad"))));
    QVERIFY(!QFile::exists(pathOf(QStringLiteral("x.bin"))));
    QCOMPARE(bytesOf(QStringLiteral("x.json")), json);
  }

  void legacyJsonWithExtraAndMissingFields() {
    put(QStringLiteral("x.json"), "{\"name\":\"a\",\"old\":true}");
    owl::core::StateFile file(QStringLiteral("x.json"));
    QCOMPARE(owl::core::readState<Saved>(file), std::optional(Saved{"a", {}}));
    QVERIFY(!QFile::exists(pathOf(QStringLiteral("x.json.bad"))));
    QVERIFY(!QFile::exists(pathOf(QStringLiteral("x.bin.bad"))));
  }

  void noFileReadsNothing() {
    owl::core::StateFile file(QStringLiteral("x.json"));
    QVERIFY(!file.exists());
    QCOMPARE(owl::core::readState<Saved>(file), std::nullopt);
  }

  void privateStaysOwnerOnly() {
    {
      owl::core::StateFile file(QStringLiteral("x.json"));
      file.setPrivate(true);
      file.setSnapshot([] { return owl::core::writeState(Saved{"s", {}}); });
      file.markDirty();
      file.flushAndWait();
    }
    QCOMPARE(QFile::permissions(pathOf(QStringLiteral("x.bin"))) &
                 (QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther |
                  QFile::WriteOther),
             QFile::Permissions());
    QVERIFY(QFile::permissions(pathOf(QStringLiteral("x.bin"))) &
            QFile::ReadOwner);
  }

  // The thumbnails' facts change all the time while a library is read: their
  // file waits longer than the usual second, and is written once.
  void longWriteDelayGathersChanges() {
    int snapshots = 0;
    owl::core::StateFile file(QStringLiteral("x.json"));
    file.setWriteDelay(std::chrono::minutes(1));
    file.setSnapshot([&snapshots] {
      ++snapshots;
      return owl::core::writeState(Saved{"d", {snapshots}});
    });
    for (int i = 0; i < 3; ++i) file.markDirty();
    QTest::qWait(1500);  // Past the usual second.
    QCOMPARE(snapshots, 0);
    QVERIFY(!QFile::exists(pathOf(QStringLiteral("x.bin"))));
    file.flushAndWait();  // The app leaving the screen doesn't wait for it.
    QCOMPARE(snapshots, 1);
    QCOMPARE(fromBin(bytesOf(QStringLiteral("x.bin"))),
             std::optional(Saved{"d", {1}}));
  }

  void shortWriteDelayWritesSoon() {
    int snapshots = 0;
    owl::core::StateFile file(QStringLiteral("x.json"));
    file.setWriteDelay(std::chrono::milliseconds(10));
    file.setSnapshot([&snapshots] {
      ++snapshots;
      return owl::core::writeState(Saved{"d", {}});
    });
    file.markDirty();
    QTRY_COMPARE_WITH_TIMEOUT(snapshots, 1, 800);  // Under the usual second.
  }
};

QTEST_MAIN(TestStateFile)
#include "tst_statefile.moc"
