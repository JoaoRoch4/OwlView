// SPDX-License-Identifier: BSD-3-Clause

#include <owl/serial/serial.h>

#include <QFile>
#include <QList>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <chrono>
#include <rfl/json.hpp>

#include "mediadb.h"
#include "posttags.h"
#include "qtreflect.h"
#include "tagcache.h"
#include "tagentry.h"

namespace {

namespace db = owl::library::database;
using owl::library::post::PostTag;

/** An empty file at name in dir, tagged with tags in media. */
bool tagFile(db::MediaDb& media, const QTemporaryDir& dir, const char* name,
             const QList<PostTag>& tags) {
  const QString path = dir.filePath(QLatin1String(name));
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly)) return false;
  file.close();
  return media.putFileTags(path, 1, tags);
}

}  // namespace

// The tags' cache (tags.bin): the database's stamp, the MessagePack through
// reflect-cpp with QString, and the file made again only when late.
class TestTagCache : public QObject {
  Q_OBJECT

 private slots:
  // A QString with accents, quotes and an emoji, and the records, there
  // and back through the MessagePack.
  void theRecordsGoThroughMessagePack() {
    const db::TagCacheFile file{db::kTagCacheVersion,
                                7,
                                {{QStringLiteral("ação_\"x\"_\U0001F600"),
                                  QStringLiteral("character"), 3},
                                 {QStringLiteral("solo"), {}, 1}}};
    const auto back =
        owl::serial::fromBytes<db::TagCacheFile>(owl::serial::toBytes(file));
    QVERIFY(static_cast<bool>(back));
    QVERIFY(*back == file);
  }

  // The stamp moves as media get tags; allTags() the used ones, the most
  // used first, with the stamp of the same read.
  void theStampFollowsTheTags() {
    QTemporaryDir dir;
    db::MediaDb media(dir.filePath(QStringLiteral("media.db")));
    QVERIFY(media.isOpen());
    const qint64 start = media.tagStamp();
    QVERIFY(tagFile(media, dir, "a.jpg",
                    {PostTag{{}, QStringLiteral("solo")},
                     PostTag{QStringLiteral("character"),
                             QStringLiteral("rouge_the_bat")}}));
    QVERIFY(media.tagStamp() > start);
    const qint64 after_one = media.tagStamp();
    QVERIFY(
        tagFile(media, dir, "b.jpg", {PostTag{{}, QStringLiteral("solo")}}));
    QVERIFY(media.tagStamp() > after_one);
    qint64 stamp = 0;
    const QList<db::TagEntry> tags = media.allTags(&stamp);
    QCOMPARE(stamp, media.tagStamp());
    QCOMPARE(tags.size(), 2);
    QCOMPARE(tags.front().name, QStringLiteral("solo"));
    QCOMPARE(tags.front().uses, 2);
    QCOMPARE(tags.back().ns, QStringLiteral("character"));
  }

  // The database's writes ask for the file; writes in a row make it once,
  // with the stamp.
  void writesInARowMakeTheFileOnce() {
    QTemporaryDir dir;
    db::MediaDb media(dir.filePath(QStringLiteral("media.db")));
    const QString path = dir.filePath(QStringLiteral("cache/tags.bin"));
    db::TagCache cache(&media, path);
    cache.setDelay(std::chrono::milliseconds{500});
    media.setTagsChanged([&cache] { cache.refresh(); });
    QVERIFY(
        tagFile(media, dir, "a.jpg", {PostTag{{}, QStringLiteral("solo")}}));
    QVERIFY(tagFile(media, dir, "b.jpg", {PostTag{{}, QStringLiteral("duo")}}));
    cache.wait();
    QCOMPARE(cache.writes(), 1);
    const auto file = db::TagCache::read(path);
    QVERIFY(file.has_value());
    QCOMPARE(file->stamp, media.tagStamp());
    QCOMPARE(file->tags.size(), size_t{2});
    media.setTagsChanged({});
  }

  // A missing, broken or other format's file is made again; one that is
  // the database's is left.
  void onlyALateFileIsMadeAgain() {
    QTemporaryDir dir;
    db::MediaDb media(dir.filePath(QStringLiteral("media.db")));
    const QString path = dir.filePath(QStringLiteral("tags.bin"));
    db::TagCache cache(&media, path);
    cache.setDelay(std::chrono::milliseconds{0});
    QVERIFY(
        tagFile(media, dir, "a.jpg", {PostTag{{}, QStringLiteral("solo")}}));
    cache.refreshIfStale();
    cache.wait();
    QCOMPARE(cache.writes(), 1);
    cache.refreshIfStale();
    cache.wait();
    QCOMPARE(cache.writes(), 1);
    {
      QFile broken(path);
      QVERIFY(broken.open(QIODevice::WriteOnly));
      broken.write("{");
    }
    cache.refreshIfStale();
    cache.wait();
    QCOMPARE(cache.writes(), 2);
    QVERIFY(db::TagCache::write(
        path,
        db::TagCacheFile{db::kTagCacheVersion + 1, media.tagStamp(), {}}));
    QVERIFY(!db::TagCache::read(path).has_value());
    cache.refreshIfStale();
    cache.wait();
    QCOMPARE(cache.writes(), 3);
    QVERIFY(db::TagCache::read(path).has_value());
  }
};

QTEST_GUILESS_MAIN(TestTagCache)
#include "tst_tagcache.moc"
