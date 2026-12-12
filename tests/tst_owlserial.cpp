// SPDX-License-Identifier: BSD-3-Clause

// owl::serial (owl-stl's owl/serial/serial.h): a struct to MessagePack and
// back, a field added later, the bytes to a file whole or not at all, an
// unreadable file set aside, a secret's file kept to its owner, and the
// dates as milliseconds (the user, 2026-12-12: "uma lib proprietaria",
// "Usa binario em vez de json").

#include <owl/serial/serial.h>
#include <sys/stat.h>

#include <QTemporaryDir>
#include <QTest>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::system_clock;

struct V1 {
  std::string name;
  std::optional<int> count;
  std::vector<std::string> tags;
  Clock::time_point when;
  bool operator==(const V1&) const = default;
};

// V1 with a field it didn't have when the bytes were written.
struct V2 {
  std::string name;
  std::optional<int> count;
  std::vector<std::string> tags;
  Clock::time_point when;
  std::string added;
};

struct Dated {
  Clock::time_point when;
};

V1 sample() {
  return {.name = "Owl",
          .count = 7,
          .tags = {"creator:someone", "blonde_hair"},
          .when = Clock::time_point(std::chrono::milliseconds(1765540800123))};
}

std::vector<std::byte> bytesOf(const std::string& text) {
  const std::span<const std::byte> bytes =
      std::as_bytes(std::span(text.data(), text.size()));
  return {bytes.begin(), bytes.end()};
}

std::string fileText(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void writeText(const fs::path& path, const std::string& text) {
  std::ofstream(path, std::ios::binary) << text;
}

// Whether any file in folder ends with owl::serial's temporary suffix.
bool hasTemp(const fs::path& folder) {
  for (const fs::directory_entry& entry : fs::directory_iterator(folder)) {
    if (entry.path().string().ends_with(owl::serial::kTempSuffix)) return true;
  }
  return false;
}

}  // namespace

class TestOwlSerial : public QObject {
  Q_OBJECT

 private slots:
  void roundTrip() {
    const V1 value = sample();
    const auto read = owl::serial::fromBytes<V1>(owl::serial::toBytes(value));
    QVERIFY(read.has_value());
    QVERIFY(*read == value);
  }

  void missingFieldDefaults() {
    const V1 value = sample();
    const auto read = owl::serial::fromBytes<V2>(owl::serial::toBytes(value));
    QVERIFY(read.has_value());
    QCOMPARE(read->added, std::string());
    QCOMPARE(read->name, value.name);
    QCOMPARE(read->count, value.count);
    QVERIFY(read->tags == value.tags);
    QVERIFY(read->when == value.when);
  }

  void notMessagePack() {
    const auto read = owl::serial::fromBytes<V1>(bytesOf("hello"));
    QVERIFY(!read.has_value());
    QVERIFY(read.error().kind == owl::serial::ErrorKind::kUnreadable);
  }

  void saveThenLoad() {
    QTemporaryDir dir;
    const fs::path path = fs::path(dir.path().toStdString()) / "state.bin";
    QVERIFY(owl::serial::save(path, sample()).has_value());
    const auto read = owl::serial::load<V1>(path);
    QVERIFY(read.has_value());
    QVERIFY(*read == sample());
    QVERIFY(!hasTemp(path.parent_path()));
  }

  void saveReplaces() {
    QTemporaryDir dir;
    const fs::path path = fs::path(dir.path().toStdString()) / "state.bin";
    QVERIFY(owl::serial::save(path, sample()).has_value());
    V1 second = sample();
    second.name = "Second";
    QVERIFY(owl::serial::save(path, second).has_value());
    const auto read = owl::serial::load<V1>(path);
    QVERIFY(read.has_value());
    QCOMPARE(read->name, std::string("Second"));
  }

  void loadMissing() {
    QTemporaryDir dir;
    const fs::path folder = dir.path().toStdString();
    const auto read = owl::serial::load<V1>(folder / "nothing.bin");
    QVERIFY(!read.has_value());
    QVERIFY(read.error().kind == owl::serial::ErrorKind::kMissing);
    QVERIFY(fs::is_empty(folder));
  }

  void loadUnreadable() {
    QTemporaryDir dir;
    const fs::path path = fs::path(dir.path().toStdString()) / "state.bin";
    writeText(path, "x");
    const auto read = owl::serial::load<V1>(path);
    QVERIFY(!read.has_value());
    QVERIFY(read.error().kind == owl::serial::ErrorKind::kUnreadable);
    QVERIFY(!fs::exists(path));
    fs::path bad = path;
    bad += owl::serial::kBadSuffix;
    QCOMPARE(fileText(bad), std::string("x"));
  }

  void leftoverTempIsIgnored() {
    QTemporaryDir dir;
    const fs::path path = fs::path(dir.path().toStdString()) / "state.bin";
    QVERIFY(owl::serial::save(path, sample()).has_value());
    fs::path temp = path;
    temp += owl::serial::kTempSuffix;
    writeText(temp, "half a write");
    const auto read = owl::serial::load<V1>(path);
    QVERIFY(read.has_value());
    QVERIFY(*read == sample());
    V1 second = sample();
    second.name = "After";
    QVERIFY(owl::serial::save(path, second).has_value());
    QCOMPARE(owl::serial::load<V1>(path)->name, std::string("After"));
    QVERIFY(!fs::exists(temp));
  }

  void ownerOnlyFileIs0600() {
    QTemporaryDir dir;
    const fs::path path = fs::path(dir.path().toStdString()) / "keys.bin";
    QVERIFY(owl::serial::save(path, sample(), owl::serial::Access::kOwnerOnly)
                .has_value());
    QVERIFY(fs::status(path).permissions() ==
            (fs::perms::owner_read | fs::perms::owner_write));
  }

  void parentMissing() {
    QTemporaryDir dir;
    const fs::path folder = dir.path().toStdString();
    const auto saved = owl::serial::save(folder / "no" / "x.bin", sample());
    QVERIFY(!saved.has_value());
    QVERIFY(saved.error().kind == owl::serial::ErrorKind::kMissing);
    QVERIFY(fs::is_empty(folder));
  }

  void textIsJson() {
    const std::string text = owl::serial::toText(sample());
    QVERIFY(text.find("\"name\":") != std::string::npos);
    QVERIFY(text.find("Owl") != std::string::npos);
  }

  void timePointsRoundTrip() {
    const std::vector<Clock::time_point> times = {
        Clock::time_point(std::chrono::milliseconds(-1)),
        Clock::time_point(),
        std::chrono::time_point_cast<std::chrono::milliseconds>(Clock::now()),
    };
    for (const Clock::time_point when : times) {
      const auto read = owl::serial::fromBytes<Dated>(
          owl::serial::toBytes(Dated{.when = when}));
      QVERIFY(read.has_value());
      QVERIFY(read->when == when);
    }
    // The largest time_point comes back as its whole milliseconds.
    const auto read = owl::serial::fromBytes<Dated>(
        owl::serial::toBytes(Dated{.when = Clock::time_point::max()}));
    QVERIFY(read.has_value());
    QVERIFY(read->when ==
            std::chrono::time_point_cast<std::chrono::milliseconds>(
                Clock::time_point::max()));
  }
};

QTEST_GUILESS_MAIN(TestOwlSerial)
#include "tst_owlserial.moc"
