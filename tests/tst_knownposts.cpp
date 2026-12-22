// SPDX-License-Identifier: BSD-3-Clause

#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>
#include <chrono>
#include <optional>

#include "downloadmanager.h"
#include "knownposts.h"
#include "mediadb.h"

namespace {

using Status = owl::jobs::DownloadManager::Status;

QUrl page(int id) {
  return QUrl(QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&"
                             "id=%1")
                  .arg(id));
}

// A post kept at path, from page.
owl::library::database::MediaDb::KeptPost kept(const QString& path,
                                               const QUrl& from) {
  owl::library::database::MediaDb::KeptPost post;
  post.path = path;
  post.info.site = QStringLiteral("rule34");
  post.info.id = QUrlQuery(from).queryItemValue(QStringLiteral("id"));
  post.info.post = from;
  return post;
}

}  // namespace

// What the server's /v1/known answers for a post (the script's contract:
// saved, queued, failed or none).
class TestKnownPosts : public QObject {
  Q_OBJECT

 private slots:
  // In flight wins; then saved (kept or done); then failed; else none.
  void theAnswers() {
    using owl::connection::bridge::KnownPosts;
    QCOMPARE(KnownPosts::answer(false, std::nullopt), QStringLiteral("none"));
    QCOMPARE(KnownPosts::answer(true, std::nullopt), QStringLiteral("saved"));
    for (const Status status : {owl::jobs::DownloadManager::Queued,
                                owl::jobs::DownloadManager::Running,
                                owl::jobs::DownloadManager::Paused}) {
      QCOMPARE(KnownPosts::answer(false, status), QStringLiteral("queued"));
      QCOMPARE(KnownPosts::answer(true, status), QStringLiteral("queued"));
    }
    QCOMPARE(KnownPosts::answer(false, owl::jobs::DownloadManager::Done),
             QStringLiteral("saved"));
    QCOMPARE(KnownPosts::answer(false, owl::jobs::DownloadManager::Failed),
             QStringLiteral("failed"));
    QCOMPARE(KnownPosts::answer(true, owl::jobs::DownloadManager::Failed),
             QStringLiteral("saved"));
    QCOMPARE(KnownPosts::answer(false, owl::jobs::DownloadManager::Cancelled),
             QStringLiteral("none"));
    QCOMPARE(KnownPosts::answer(true, owl::jobs::DownloadManager::Cancelled),
             QStringLiteral("saved"));
  }

  // The posts the database keeps, read off the GUI thread once made.
  void theDatabaseIsRead() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    QVERIFY(db.putPost(kept(QStringLiteral("/m/a.jpg"), page(12))));
    owl::connection::bridge::KnownPosts known;
    known.flush();
    QCOMPARE(known.of(page(12), std::nullopt), QStringLiteral("saved"));
    QCOMPARE(known.of(page(13), std::nullopt), QStringLiteral("none"));
    QCOMPARE(known.of(page(13), owl::jobs::DownloadManager::Running),
             QStringLiteral("queued"));
  }

  // A post kept under its listing's link (before 2026-12-22 the queue kept
  // the page as the script sent it, its search with it): the same post.
  void aPostKeptUnderASearchIsKnown() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    QUrl searched = page(12);
    searched.setQuery(searched.query() + QStringLiteral("&tags=cat"));
    QVERIFY(db.putPost(kept(QStringLiteral("/m/a.jpg"), searched)));
    owl::connection::bridge::KnownPosts known;
    known.flush();
    QCOMPARE(known.of(page(12), std::nullopt), QStringLiteral("saved"));
  }

  // The file's md5 the script sends (the thumbnail's name): a file the app
  // has under another post, or another address, is saved (the user,
  // 2026-12-22: "mandar um ping pro app para ver se o MD5 já foi baixado").
  void aFileKeptIsKnownByItsMd5() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::library::database::MediaDb::KeptPost post =
        kept(QStringLiteral("/m/a.jpg"), page(12));
    post.info.md5 = QStringLiteral("0123456789abcdef0123456789abcdef");
    QVERIFY(db.putPost(post));
    owl::connection::bridge::KnownPosts known;
    known.flush();
    QCOMPARE(known.of(page(99), std::nullopt, post.info.md5),
             QStringLiteral("saved"));
    QCOMPARE(known.of(page(99), std::nullopt,
                      QStringLiteral("ffffffffffffffffffffffffffffffff")),
             QStringLiteral("none"));
    QCOMPARE(known.of(page(99), std::nullopt, QString()),
             QStringLiteral("none"));
  }

  // A post kept later is seen once the copy is stale and read again.
  void aStaleCopyIsReadAgain() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::connection::bridge::KnownPosts known(std::chrono::milliseconds(0));
    known.flush();
    QCOMPARE(known.of(page(12), std::nullopt), QStringLiteral("none"));
    known.flush();  // The read that answer asked for, before the post.
    QVERIFY(db.putPost(kept(QStringLiteral("/m/a.jpg"), page(12))));
    // This answer is the old copy's; it asks for a new one.
    QCOMPARE(known.of(page(12), std::nullopt), QStringLiteral("none"));
    known.flush();
    QCOMPARE(known.of(page(12), std::nullopt), QStringLiteral("saved"));
  }

  // No database (a test, or before main() makes it): nothing is kept.
  void noDatabase() {
    owl::connection::bridge::KnownPosts known;
    known.flush();
    QCOMPARE(known.of(page(12), std::nullopt), QStringLiteral("none"));
  }
};

QTEST_MAIN(TestKnownPosts)
#include "tst_knownposts.moc"
