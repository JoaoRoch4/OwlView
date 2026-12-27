// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <future>
#include <optional>
#include <rfl/json.hpp>
#include <string>
#include <vector>

#include "gallerydl.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
// What tests/data/gallerydl/fake-gallery-dl.py records (FAKE_ARGS), read by
// reflect-cpp: in a named namespace, since a struct reflect-cpp reads as a
// field of another needs linkage (an anonymous namespace's fails to build).
namespace fake {
struct SeenFile {
  std::string text;
  int mode = 0;
};
struct FakeRecord {
  std::vector<std::string> argv;
  std::optional<SeenFile> config;
  std::optional<SeenFile> cookies;
};
}  // namespace fake

namespace {

using fake::FakeRecord;

const QUrl kPost(
    QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1"));

// Whether pid runs: a zombie (killed, its parent gone, not yet reaped by
// init) doesn't.
bool runs(qint64 pid) {
  QFile stat(QStringLiteral("/proc/%1/stat").arg(pid));
  if (!stat.open(QIODevice::ReadOnly)) return false;
  const QByteArray text = stat.readAll();
  const qsizetype end = text.lastIndexOf(')');
  return end >= 0 && text.size() > end + 2 && text.at(end + 2) != 'Z';
}

owl::connection::gallery::BoardLogin login() {
  owl::connection::gallery::BoardLogin login;
  login.apiKey = QStringLiteral("0123456789abcdef0123456789abcdef");
  login.userId = QStringLiteral("42");
  login.cookie =
      QStringLiteral("user_id=42; pass_hash=secretsecret; cf_clearance=cf");
  login.userAgent = QStringLiteral("Mozilla/5.0 Test");
  return login;
}

}  // namespace

class TestGalleryDl : public QObject {
  Q_OBJECT

 private:
  QTemporaryDir scratch_;

  QString record() const {
    return scratch_.filePath(QStringLiteral("record.json"));
  }
  FakeRecord recorded() const {
    QFile file(record());
    if (!file.open(QIODevice::ReadOnly)) return {};
    const auto read = rfl::json::read<FakeRecord, rfl::DefaultIfMissing>(
        file.readAll().toStdString());
    return read ? *read : FakeRecord{};
  }

 private slots:
  void initTestCase() {
    qputenv("MEDIAPLAYER_GALLERYDL",
            QByteArray(TESTS_DATA_DIR "/gallerydl/fake-gallery-dl.py"));
    qputenv("FAKE_ARGS", record().toUtf8());
  }

  void init() { qputenv("FAKE_MODE", "ok"); }

  void downloadsFileAndMetadata() {
    QTemporaryDir dir;
    const owl::connection::gallery::gallerydl::Run run =
        owl::connection::gallery::gallerydl::run(kPost, dir.path(), false,
                                                 QStringLiteral("t1"));
    QCOMPARE(run.error, QString());
    QCOMPARE(run.files, QStringList{dir.filePath(QStringLiteral("a.jpg"))});
    QCOMPARE(run.metadata, dir.filePath(QStringLiteral("a.jpg.json")));
    const std::vector<std::string> argv = recorded().argv;
    for (const char* option : {"--write-metadata", "tags=false", "-D"}) {
      QVERIFY2(std::ranges::find(argv, std::string(option)) != argv.end(),
               option);
    }
    // Never the post's page, which Cloudflare challenges (the user,
    // 2026-12-14: "Com o tags true ele tenta acessar o site direto e o tags
    // false ele usa a API").
    QVERIFY(std::ranges::find(argv, std::string("tags=true")) == argv.end());
    QCOMPARE(argv.back(), kPost.toString(QUrl::FullyEncoded).toStdString());
  }

  void metadataOnlyWritesNoFile() {
    QTemporaryDir dir;
    const owl::connection::gallery::gallerydl::Run run =
        owl::connection::gallery::gallerydl::run(kPost, dir.path(), true,
                                                 QStringLiteral("t2"));
    QCOMPARE(run.error, QString());
    QVERIFY(run.files.isEmpty());
    QCOMPARE(run.metadata, dir.filePath(QStringLiteral("a.jpg.json")));
    const std::vector<std::string> argv = recorded().argv;
    QVERIFY(std::ranges::find(argv, std::string("--no-download")) !=
            argv.end());
  }

  void failureSaysWhy() {
    qputenv("FAKE_MODE", "fail");
    QTemporaryDir dir;
    const owl::connection::gallery::gallerydl::Run run =
        owl::connection::gallery::gallerydl::run(kPost, dir.path(), false,
                                                 QStringLiteral("t3"));
    QVERIFY2(run.error.contains(QStringLiteral("unsupported URL")),
             qPrintable(run.error));
    QVERIFY(run.files.isEmpty());
    // Its own words go to the log too (the user, 2026-12-16: "O app precisa
    // de mais log").
    QVERIFY2(run.output.contains(QStringLiteral("unsupported URL")),
             qPrintable(run.output));
  }

  // What reaches the log: gallery-dl's last lines, never a secret of the
  // login (an API link it printed carries the key).
  void theLogSeesNoSecret() {
    QStringList lines;
    for (int i = 0; i < 20; ++i) lines << QStringLiteral("line %1").arg(i);
    lines << QStringLiteral(
        "[urllib3] GET https://api.rule34.xxx/?page=dapi&api_key=0123abcd&"
        "user_id=42&id=1");
    lines << QStringLiteral("Cookie: user_id=42; pass_hash=secretsecret");
    const QString shown =
        owl::connection::gallery::gallerydl::forLog(lines.join(u'\n'));
    QVERIFY2(!shown.contains(QStringLiteral("0123abcd")), qPrintable(shown));
    QVERIFY2(!shown.contains(QStringLiteral("secretsecret")),
             qPrintable(shown));
    QVERIFY2(!shown.contains(QStringLiteral("=42")), qPrintable(shown));
    QVERIFY(shown.contains(QStringLiteral("page=dapi")));
    QVERIFY(shown.contains(QStringLiteral("line 19")));
    QVERIFY(!shown.contains(QStringLiteral("line 12 ")));
  }

  void cancelStopsAtOnce() {
    qputenv("FAKE_MODE", "hang");
    QTemporaryDir dir;
    QElapsedTimer clock;
    clock.start();
    auto running = std::async(std::launch::async, [&dir] {
      return owl::connection::gallery::gallerydl::run(kPost, dir.path(), false,
                                                      QStringLiteral("t4"));
    });
    QTest::qWait(500);
    owl::connection::gallery::gallerydl::cancel(QStringLiteral("t4"));
    const owl::connection::gallery::gallerydl::Run run = running.get();
    QVERIFY2(clock.elapsed() < 5000,
             qPrintable(QString::number(clock.elapsed())));
    QVERIFY(!run.error.isEmpty());
  }

  // A cancel also stops what gallery-dl started (its whole process group):
  // Python's children outlived a Cancel (the user, 2026-12-27: "a e b em
  // owl::async::process").
  void cancelEndsRun() {
    qputenv("FAKE_MODE", "child");
    const QString child = scratch_.filePath(QStringLiteral("child.pid"));
    qputenv("FAKE_CHILD", QFile::encodeName(child));
    QTemporaryDir dir;
    QElapsedTimer clock;
    clock.start();
    auto running = std::async(std::launch::async, [&dir] {
      return owl::connection::gallery::gallerydl::run(kPost, dir.path(), false,
                                                      QStringLiteral("t4c"));
    });
    QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(child), 5000);
    QFile file(child);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const qint64 pid = file.readAll().trimmed().toLongLong();
    QVERIFY(pid > 0);
    owl::connection::gallery::gallerydl::cancel(QStringLiteral("t4c"));
    const owl::connection::gallery::gallerydl::Run run = running.get();
    QVERIFY2(clock.elapsed() < 10000,
             qPrintable(QString::number(clock.elapsed())));
    QVERIFY(!run.error.isEmpty());
    QTRY_VERIFY2_WITH_TIMEOUT(!runs(pid), qPrintable(QString::number(pid)),
                              5000);
  }

  // Stopped before it began (the app closing as a download starts): it never
  // starts. It ran on, and closing waited for it (2026-12-24).
  void aCancelBeforeItBegins() {
    qputenv("FAKE_MODE", "hang");
    QTemporaryDir dir;
    QElapsedTimer clock;
    clock.start();
    owl::connection::gallery::gallerydl::cancel(QStringLiteral("t4b"));
    const owl::connection::gallery::gallerydl::Run run =
        owl::connection::gallery::gallerydl::run(kPost, dir.path(), false,
                                                 QStringLiteral("t4b"));
    QVERIFY(!run.error.isEmpty());
    QVERIFY2(clock.elapsed() < 5000,
             qPrintable(QString::number(clock.elapsed())));
  }

  void twoFilesBothListed() {
    qputenv("FAKE_MODE", "two");
    QTemporaryDir dir;
    const owl::connection::gallery::gallerydl::Run run =
        owl::connection::gallery::gallerydl::run(kPost, dir.path(), false,
                                                 QStringLiteral("t5"));
    QStringList files = run.files;
    files.sort();
    QCOMPARE(files, QStringList({dir.filePath(QStringLiteral("a.jpg")),
                                 dir.filePath(QStringLiteral("b.jpg"))}));
  }

  // The key and the cookie reach gallery-dl in files of the run's own (600),
  // gone once it ends; never on its command line.
  void credentialsOnlyInTheRunFolder() {
    QTemporaryDir dir;
    const owl::connection::gallery::gallerydl::Run run =
        owl::connection::gallery::gallerydl::run(kPost, dir.path(), false,
                                                 QStringLiteral("t6"), login());
    QCOMPARE(run.error, QString());
    const FakeRecord seen = recorded();
    for (const std::string& arg : seen.argv) {
      QVERIFY2(arg.find("0123456789abcdef") == std::string::npos, arg.c_str());
      QVERIFY2(arg.find("secretsecret") == std::string::npos, arg.c_str());
    }
    QVERIFY(seen.config.has_value());
    QCOMPARE(seen.config->mode, 0600);
    QVERIFY(seen.config->text.find("0123456789abcdef0123456789abcdef") !=
            std::string::npos);
    QVERIFY(seen.config->text.find("\"user-id\"") != std::string::npos);
    QVERIFY(seen.cookies.has_value());
    QCOMPARE(seen.cookies->mode, 0600);
    QVERIFY(seen.cookies->text.find("pass_hash\tsecretsecret") !=
            std::string::npos);
    QVERIFY(seen.cookies->text.find(".rule34.xxx") != std::string::npos);
    const QStringList left = QDir(dir.path()).entryList(QDir::Files);
    QVERIFY2(!left.contains(QStringLiteral("config.json")),
             qPrintable(left.join(u',')));
    QVERIFY(!left.contains(QStringLiteral("cookies.txt")));
  }

  // A key alone (pasted, no browser login): no empty User-Agent, no null in
  // gallery-dl's config, which would send an empty header.
  void keyAloneWritesNoNulls() {
    QTemporaryDir dir;
    owl::connection::gallery::BoardLogin key_only;
    key_only.apiKey = QStringLiteral("0123456789abcdef0123456789abcdef");
    key_only.userId = QStringLiteral("42");
    owl::connection::gallery::gallerydl::run(kPost, dir.path(), false,
                                             QStringLiteral("t8"), key_only);
    const FakeRecord seen = recorded();
    QVERIFY(seen.config.has_value());
    QVERIFY2(seen.config->text.find("null") == std::string::npos,
             seen.config->text.c_str());
    QVERIFY(seen.config->text.find("user-agent") == std::string::npos);
    QVERIFY(!seen.cookies.has_value());
  }

  // The cookie's cf_clearance holds only with its browser's User-Agent.
  void userAgentGoesToGalleryDl() {
    QTemporaryDir dir;
    owl::connection::gallery::gallerydl::run(kPost, dir.path(), false,
                                             QStringLiteral("t7"), login());
    const FakeRecord seen = recorded();
    QVERIFY(seen.config.has_value());
    QVERIFY(seen.config->text.find("Mozilla/5.0 Test") != std::string::npos);
  }
};

QTEST_GUILESS_MAIN(TestGalleryDl)
#include "tst_gallerydl.moc"
