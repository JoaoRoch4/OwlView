// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QFile>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QUrl>
#include <memory>

#include "httpstub.h"
#include "stillpicture.h"

using owl::connection::web::StreamFetch;
using owl::media::playback::StillPicture;

namespace {

constexpr int kTimeoutMs = 20'000;

QUrl file(const QString& name) {
  return QUrl::fromLocalFile(QStringLiteral(TESTS_DATA_DIR "/media/") + name);
}

}  // namespace

// Real files on the reader the player starts: a song with a picture that
// never changes is heard, a video is watched (the user, 2026-12-24).
class TestStillPicture : public QObject {
  Q_OBJECT

 private slots:
  void files_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("still");
    QTest::newRow("the same frame, 25 a second") << "still.mp4" << true;
    QTest::newRow("a single frame") << "lone.mp4" << true;
    QTest::newRow("a video") << "long.mp4" << false;
    QTest::newRow("a video of several tracks") << "tracks.mkv" << false;
    QTest::newRow("no video at all") << "cover.mp3" << false;
  }

  void files() {
    QFETCH(const QString, name);
    QFETCH(const bool, still);
    StillPicture picture;
    picture.setWait(0);
    const QSignalSpy changed(&picture, &StillPicture::changed);
    picture.look(file(name), nullptr);
    if (still) {
      QTRY_VERIFY_WITH_TIMEOUT(picture.still(), kTimeoutMs);
      QCOMPARE(changed.count(), 1);
    } else {
      QTest::qWait(600);
      QVERIFY(!picture.still());
      QCOMPARE(changed.count(), 0);
    }
  }

  // What was known of one doesn't pass to the next, nor does an answer that
  // comes late.
  void theNextIsItsOwn() {
    StillPicture picture;
    picture.setWait(0);
    picture.look(file(QStringLiteral("still.mp4")), nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(picture.still(), kTimeoutMs);
    picture.look(file(QStringLiteral("long.mp4")), nullptr);
    QVERIFY(!picture.still());
    picture.look(file(QStringLiteral("still.mp4")), nullptr);
    QTest::qWait(1);  // Its reading begins.
    picture.forget();
    QTest::qWait(600);
    QVERIFY(!picture.still());
  }

  // From the web, while it comes.
  void aLink() {
    QFile song(file(QStringLiteral("still.mp4")).toLocalFile());
    QVERIFY(song.open(QIODevice::ReadOnly));
    HttpStub server;
    server.serve(QStringLiteral("/a.mp4"), song.readAll(), {});
    const QUrl url = server.url(QStringLiteral("/a.mp4"));
    StillPicture picture;
    picture.setWait(200);
    picture.look(url, std::make_shared<StreamFetch>(url));
    QTRY_VERIFY_WITH_TIMEOUT(picture.still(), kTimeoutMs);
  }

  // A link nobody brings ahead isn't read.
  void aLinkOnItsOwn() {
    StillPicture picture;
    picture.setWait(0);
    picture.look(QUrl(QStringLiteral("https://x.test/a.m3u8")), nullptr);
    QTest::qWait(100);
    QVERIFY(!picture.still());
  }
};

QTEST_GUILESS_MAIN(TestStillPicture)
#include "tst_stillpicture.moc"
