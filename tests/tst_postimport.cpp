// SPDX-License-Identifier: BSD-3-Clause

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include "mediadb.h"
#include "postimport.h"
#include "posttags.h"
#include "tagfile.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
namespace {

QByteArray bytesOf(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// A fixture copied into dir under name.
QString place(const char* fixture, const QString& dir, const QString& name) {
  QDir().mkpath(dir);
  const QString to = QDir(dir).filePath(name);
  QFile::copy(QStringLiteral(TESTS_DATA_DIR "/") + QLatin1String(fixture), to);
  QFile(to).setPermissions(QFile::ReadOwner | QFile::WriteOwner);
  return to;
}

const QUrl kPost(
    QStringLiteral("https://safebooru.org/index.php?page=post&s=view&id=7"));

owl::library::post::PostInfo safebooru() {
  const std::optional<owl::library::post::PostInfo> info =
      owl::library::post::postInfoFromJson(
          bytesOf(QStringLiteral(TESTS_DATA_DIR "/posttags/safebooru.json")),
          kPost);
  return info ? *info : owl::library::post::PostInfo{};
}

}  // namespace

class TestPostImport : public QObject {
  Q_OBJECT

 private:
  QTemporaryDir root_;
  QString run() const { return root_.filePath(QStringLiteral("run")); }
  QString videos() const { return root_.filePath(QStringLiteral("Movies")); }
  QString pictures() const {
    return root_.filePath(QStringLiteral("Pictures"));
  }

 private slots:
  void init() {
    for (const QString& dir : {run(), videos(), pictures()}) {
      QDir(dir).removeRecursively();
      QDir().mkpath(dir);
    }
  }

  void importsAndTags() {
    owl::library::database::MediaDb db(root_.filePath(QStringLiteral("a.db")));
    const QString file =
        place("tags/sample.jpg", run(), QStringLiteral("safebooru_7.jpg"));
    const owl::library::post::Import result = owl::library::post::importPost(
        {file}, safebooru(), videos(), pictures(), &db);
    QCOMPARE(result.error, QString());
    QCOMPARE(result.files.size(), qsizetype{1});
    const owl::library::post::ImportedFile& imported = result.files.front();
    QCOMPARE(QFileInfo(imported.path).absolutePath(), pictures());
    QVERIFY(imported.inFile);
    QCOMPARE(imported.tags, safebooru().tags.size());
    QVERIFY(!QFileInfo::exists(file));
    const std::optional<owl::library::post::PostInfo> read =
        owl::library::post::readTags(imported.path);
    QVERIFY(read.has_value());
    QCOMPARE(read->post, kPost);
    const std::optional<owl::library::database::MediaDb::KeptPost> kept =
        db.postByUrl(kPost);
    QVERIFY(kept.has_value());
    QCOMPARE(kept->path, imported.path);
  }

  // A GIF goes with the videos, as the downloads do.
  void gifGoesWithTheVideos() {
    owl::library::database::MediaDb db(root_.filePath(QStringLiteral("b.db")));
    const QString file =
        place("tags/sample.gif", run(), QStringLiteral("safebooru_7.gif"));
    const owl::library::post::Import result = owl::library::post::importPost(
        {file}, safebooru(), videos(), pictures(), &db);
    QCOMPARE(result.files.size(), qsizetype{1});
    QCOMPARE(QFileInfo(result.files.front().path).absolutePath(), videos());
  }

  void importsEveryFileOfAPost() {
    owl::library::database::MediaDb db(root_.filePath(QStringLiteral("c.db")));
    const QString jpg =
        place("tags/sample.jpg", run(), QStringLiteral("p_1.jpg"));
    const QString png =
        place("tags/sample.png", run(), QStringLiteral("p_2.png"));
    const owl::library::post::Import result = owl::library::post::importPost(
        {jpg, png}, safebooru(), videos(), pictures(), &db);
    QCOMPARE(result.files.size(), qsizetype{2});
    for (const owl::library::post::ImportedFile& file : result.files) {
      QVERIFY(file.inFile);
      QVERIFY(file.tags > 0);
      QVERIFY(QFileInfo::exists(file.path));
    }
  }

  void neverOverwritesAFileInTheFolder() {
    owl::library::database::MediaDb db(root_.filePath(QStringLiteral("d.db")));
    const QString old =
        place("tags/sample.png", pictures(), QStringLiteral("a.jpg"));
    const QByteArray before = bytesOf(old);
    const QString file =
        place("tags/sample.jpg", run(), QStringLiteral("a.jpg"));
    const owl::library::post::Import result = owl::library::post::importPost(
        {file}, safebooru(), videos(), pictures(), &db);
    QCOMPARE(result.files.size(), qsizetype{1});
    QCOMPARE(QFileInfo(result.files.front().path).fileName(),
             QStringLiteral("a (2).jpg"));
    QCOMPARE(bytesOf(old), before);
  }

  // A file nothing writes into keeps its bytes; the tags go to the app.
  void unwritableFileKeepsItsBytes() {
    owl::library::database::MediaDb db(root_.filePath(QStringLiteral("e.db")));
    const QString file =
        place("posttags/safebooru.json", run(), QStringLiteral("notes.txt"));
    const QByteArray before = bytesOf(file);
    const owl::library::post::Import result = owl::library::post::importPost(
        {file}, safebooru(), videos(), pictures(), &db);
    QCOMPARE(result.files.size(), qsizetype{1});
    const owl::library::post::ImportedFile& imported = result.files.front();
    QVERIFY(!imported.inFile);
    QVERIFY(!imported.redownload);
    QVERIFY(imported.tags > 0);
    QCOMPARE(bytesOf(imported.path), before);
    QVERIFY(db.postByUrl(kPost).has_value());
  }

  // A taggable format whose write in place fails may be damaged: asked to
  // be downloaded again (the user's call). A format with no tags inside
  // (the .txt above) isn't.
  void aFailedWriteAsksForTheFileAgain() {
    owl::library::database::MediaDb db(root_.filePath(QStringLiteral("h.db")));
    const QString file = QDir(run()).filePath(QStringLiteral("broken.mp4"));
    {
      QFile out(file);
      QVERIFY(out.open(QIODevice::WriteOnly));
      out.write(QByteArray(200, 'x'));
    }
    const owl::library::post::Import result = owl::library::post::importPost(
        {file}, safebooru(), videos(), pictures(), &db);
    QCOMPARE(result.files.size(), qsizetype{1});
    QVERIFY(!result.files.front().inFile);
    QVERIFY(result.files.front().redownload);
  }

  // Downloaded again: the tags to the app only, the file untouched.
  void noWriteLeavesTheFileAlone() {
    owl::library::database::MediaDb db(root_.filePath(QStringLiteral("i.db")));
    const QString file =
        place("tags/sample.jpg", run(), QStringLiteral("again.jpg"));
    const QByteArray before = bytesOf(file);
    const owl::library::post::Import result = owl::library::post::importPost(
        {file}, safebooru(), videos(), pictures(), &db, true, false);
    QCOMPARE(result.files.size(), qsizetype{1});
    QVERIFY(!result.files.front().inFile);
    QVERIFY(!result.files.front().redownload);
    QCOMPARE(bytesOf(result.files.front().path), before);
    QVERIFY(db.postByUrl(kPost).has_value());
  }

  // The Hydrus-style hash is the file's as it came, before the tags.
  void sha256IsOfTheFileAsItCame() {
    owl::library::database::MediaDb db(root_.filePath(QStringLiteral("f.db")));
    const QString file =
        place("tags/sample.jpg", run(), QStringLiteral("h.jpg"));
    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(bytesOf(file), QCryptographicHash::Sha256)
            .toHex());
    owl::library::post::importPost({file}, safebooru(), videos(), pictures(),
                                   &db);
    const std::optional<owl::library::database::MediaDb::KeptPost> kept =
        db.postByUrl(kPost);
    QVERIFY(kept.has_value());
    QCOMPARE(kept->sha256, hash);
  }

  // gallery-dl's run: each file's .json read, the run's folder gone.
  void galleryRunImportsAndCleansUp() {
    owl::library::database::MediaDb db(root_.filePath(QStringLiteral("g.db")));
    owl::connection::gallery::gallerydl::Run gallery;
    gallery.files = {place("tags/sample.jpg", run(), QStringLiteral("a.jpg"))};
    gallery.metadata =
        place("posttags/safebooru.json", run(), QStringLiteral("a.jpg.json"));
    const owl::library::post::Import result =
        owl::library::post::importGalleryRun(gallery, kPost, videos(),
                                             pictures(), &db);
    QCOMPARE(result.files.size(), qsizetype{1});
    QVERIFY(result.files.front().tags > 0);
    QVERIFY(!QFileInfo::exists(run()));
    QVERIFY(db.postByUrl(kPost).has_value());
  }
};

QTEST_MAIN(TestPostImport)
#include "tst_postimport.moc"
