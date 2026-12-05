// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>

#include "posttags.h"
#include "tagfile.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
namespace {

QByteArray bytesOf(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// A fixture of tests/data/tags copied into dir, to be written.
QString copyFixture(const char* name, const QTemporaryDir& dir) {
  const QString to = dir.filePath(QLatin1String(name));
  QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/") + QLatin1String(name),
              to);
  QFile(to).setPermissions(QFile::ReadOwner | QFile::WriteOwner);
  return to;
}

// A post as gallery-dl's metadata gives it (rule34's, 19445441).
owl::library::post::PostInfo post() {
  owl::library::post::PostInfo info;
  info.site = QStringLiteral("rule34");
  info.id = QStringLiteral("19445441");
  info.post = QUrl(QStringLiteral(
      "https://rule34.xxx/index.php?page=post&s=view&id=19445441"));
  info.source = QUrl(QStringLiteral("https://x.com/someone/status/1"));
  info.md5 = QStringLiteral("e1f777e9f979b6b26ee3513936a012b8");
  info.tags = {
      {QStringLiteral("creator"), QStringLiteral("some_artist")},
      {QStringLiteral("character"), QStringLiteral("air_shakur_(umamusume)")},
      {QStringLiteral("series"), QStringLiteral("umamusume")},
      {QStringLiteral("meta"), QStringLiteral("sfw")},
      {QString(), QStringLiteral("landscape")},
      {QString(), QStringLiteral("re:zero")},
      {QStringLiteral("rating"), QStringLiteral("questionable")}};
  return info;
}

bool sameTags(QList<owl::library::post::PostTag> a,
              QList<owl::library::post::PostTag> b) {
  const auto byText = [](const owl::library::post::PostTag& x,
                         const owl::library::post::PostTag& y) {
    return x.text() < y.text();
  };
  std::ranges::sort(a, byText);
  std::ranges::sort(b, byText);
  return a == b;
}

// The payload of MP4's top-level mdat box (the frames).
QByteArray mdatOf(const QByteArray& mp4) {
  qsizetype at = 0;
  while (at + 8 <= mp4.size()) {
    const auto size = static_cast<qsizetype>(
        (quint32(quint8(mp4[at])) << 24) |
        (quint32(quint8(mp4[at + 1])) << 16) |
        (quint32(quint8(mp4[at + 2])) << 8) | quint32(quint8(mp4[at + 3])));
    if (size < 8) return {};
    if (mp4.mid(at + 4, 4) == "mdat") return mp4.mid(at + 8, size - 8);
    at += size;
  }
  return {};
}

// The first Matroska Cluster element (its id, size and the frames).
QByteArray clusterOf(const QByteArray& webm) {
  const qsizetype at = webm.indexOf(QByteArray("\x1F\x43\xB6\x75", 4));
  if (at < 0 || at + 5 > webm.size()) return {};
  // The size, an EBML variable-length integer after the id.
  const auto first = quint8(webm[at + 4]);
  int length = 1;
  while (length <= 8 && !(first & (0x80 >> (length - 1)))) ++length;
  if (length > 8 || at + 4 + length > webm.size()) return {};
  quint64 size = first & (0xFF >> length);
  for (int i = 1; i < length; ++i)
    size = (size << 8) | quint8(webm[at + 4 + i]);
  return webm.mid(at, 4 + length + static_cast<qsizetype>(size));
}

}  // namespace

class TestTagFile : public QObject {
  Q_OBJECT

 private:
  void roundTrip(const char* fixture) {
    QTemporaryDir dir;
    const QString path = copyFixture(fixture, dir);
    QVERIFY(owl::library::post::writeTags(path, post()));
    const std::optional<owl::library::post::PostInfo> read =
        owl::library::post::readTags(path);
    QVERIFY(read.has_value());
    QCOMPARE(read->site, post().site);
    QCOMPARE(read->id, post().id);
    QCOMPARE(read->post, post().post);
    QCOMPARE(read->source, post().source);
    QCOMPARE(read->md5, post().md5);
    QVERIFY(sameTags(read->tags, post().tags));
    QVERIFY(!QFileInfo::exists(owl::library::post::taggingCopyOf(path)));
  }

 private slots:
  void mp4RoundTrip() { roundTrip("sample.mp4"); }
  void jpegRoundTrip() { roundTrip("sample.jpg"); }
  void pngRoundTrip() { roundTrip("sample.png"); }
  void webpRoundTrip() { roundTrip("sample.webp"); }
  void tiffRoundTrip() { roundTrip("sample.tiff"); }
  void gifRoundTrip() { roundTrip("sample.gif"); }

  // The XMP goes beside the pixels, never into them.
  void pixelsUntouched() {
    QTemporaryDir dir;
    for (const char* name : {"sample.jpg", "sample.png"}) {
      const QString path = copyFixture(name, dir);
      const QImage before(path);
      QVERIFY2(!before.isNull(), name);
      QVERIFY(owl::library::post::writeTags(path, post()));
      QCOMPARE(QImage(path), before);
    }
  }

  // digiKam's and Lightroom's tree: "ns|name", a general tag alone.
  void hierarchicalSubject() {
    const QByteArray packet = owl::library::post::xmpPacket(post());
    QVERIFY(packet.contains("lr:hierarchicalSubject"));
    QVERIFY(packet.contains("creator|some_artist"));
    QVERIFY(packet.contains("<rdf:li>landscape</rdf:li>"));
    QVERIFY(packet.contains("creator:some_artist"));
    const std::optional<owl::library::post::PostInfo> back =
        owl::library::post::postInfoFromXmp(packet);
    QVERIFY(back.has_value());
    QVERIFY(sameTags(back->tags, post().tags));
    QCOMPARE(back->post, post().post);
  }

  // Nothing writes inside an AVIF: a .xmp beside it, the AVIF untouched.
  void avifGetsASidecar() {
    QTemporaryDir dir;
    const QString path = copyFixture("sample.avif", dir);
    const QByteArray before = bytesOf(path);
    QVERIFY(owl::library::post::writeTags(path, post()));
    QCOMPARE(bytesOf(path), before);
    QVERIFY(QFileInfo::exists(path + QStringLiteral(".xmp")));
    const std::optional<owl::library::post::PostInfo> read =
        owl::library::post::readTags(path);
    QVERIFY(read.has_value());
    QVERIFY(sameTags(read->tags, post().tags));
  }
  void matroskaRoundTrip() { roundTrip("sample.webm"); }

  // The tags go around the frames, never into them.
  void videoStreamUntouched() {
    QTemporaryDir dir;
    const QString mp4 = copyFixture("sample.mp4", dir);
    const QByteArray frames = mdatOf(bytesOf(mp4));
    QVERIFY(!frames.isEmpty());
    QVERIFY(owl::library::post::writeTags(mp4, post()));
    QCOMPARE(mdatOf(bytesOf(mp4)), frames);
    const QString webm = copyFixture("sample.webm", dir);
    const QByteArray cluster = clusterOf(bytesOf(webm));
    QVERIFY(!cluster.isEmpty());
    QVERIFY(owl::library::post::writeTags(webm, post()));
    QCOMPARE(clusterOf(bytesOf(webm)), cluster);
  }

  // Matroska's KEYWORDS separates tags by commas: a comma in a name stays.
  void matroskaKeepsCommasInTags() {
    QTemporaryDir dir;
    const QString path = copyFixture("sample.webm", dir);
    owl::library::post::PostInfo info = post();
    info.tags.append(
        owl::library::post::PostTag{QString(), QStringLiteral("hello,_world")});
    QVERIFY(owl::library::post::writeTags(path, info));
    const std::optional<owl::library::post::PostInfo> read =
        owl::library::post::readTags(path);
    QVERIFY(read.has_value());
    QVERIFY(read->tags.contains(owl::library::post::PostTag{
        QString(), QStringLiteral("hello,_world")}));
    QVERIFY(sameTags(read->tags, info.tags));
  }

  void formats() {
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("/a/b.MP4")),
             owl::library::post::TagFormat::kMp4);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.m4v")),
             owl::library::post::TagFormat::kMp4);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.mov")),
             owl::library::post::TagFormat::kMp4);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.webm")),
             owl::library::post::TagFormat::kMatroska);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.mkv")),
             owl::library::post::TagFormat::kMatroska);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.jpg")),
             owl::library::post::TagFormat::kXmpInside);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.jpeg")),
             owl::library::post::TagFormat::kXmpInside);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.png")),
             owl::library::post::TagFormat::kXmpInside);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.webp")),
             owl::library::post::TagFormat::kXmpInside);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.tiff")),
             owl::library::post::TagFormat::kXmpInside);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.gif")),
             owl::library::post::TagFormat::kGif);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.avif")),
             owl::library::post::TagFormat::kXmpSidecar);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.heic")),
             owl::library::post::TagFormat::kXmpSidecar);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.jxl")),
             owl::library::post::TagFormat::kXmpSidecar);
    // No room for metadata inside a BMP, TGA or ICO: a .xmp beside it.
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.bmp")),
             owl::library::post::TagFormat::kXmpSidecar);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.tga")),
             owl::library::post::TagFormat::kXmpSidecar);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.ico")),
             owl::library::post::TagFormat::kXmpSidecar);
    QCOMPARE(owl::library::post::tagFormatOf(QStringLiteral("b.txt")),
             owl::library::post::TagFormat::kNone);
  }

  // No whole copy of a big video (the user's request, 2026-11-25): a file
  // just downloaded is written in place, an old one through a copy only
  // while it is small.
  void aCopyOnlyWhereItIsCheap() {
    QVERIFY(!owl::library::post::writesThroughACopy(
        10, owl::library::post::TagWrite::kInPlace));
    QVERIFY(!owl::library::post::writesThroughACopy(
        owl::library::post::kCopyUpTo * 16,
        owl::library::post::TagWrite::kInPlace));
    QVERIFY(owl::library::post::writesThroughACopy(
        10, owl::library::post::TagWrite::kSafe));
    QVERIFY(owl::library::post::writesThroughACopy(
        owl::library::post::kCopyUpTo, owl::library::post::TagWrite::kSafe));
    QVERIFY(!owl::library::post::writesThroughACopy(
        owl::library::post::kCopyUpTo + 1,
        owl::library::post::TagWrite::kSafe));
  }

  // In place, the same tags come back, for every format, and no copy is
  // left beside it.
  void inPlaceRoundTrip() {
    for (const char* name : {"sample.mp4", "sample.webm", "sample.jpg",
                             "sample.png", "sample.gif"}) {
      QTemporaryDir dir;
      const QString path = copyFixture(name, dir);
      QVERIFY2(owl::library::post::writeTags(
                   path, post(), owl::library::post::TagWrite::kInPlace),
               name);
      const std::optional<owl::library::post::PostInfo> read =
          owl::library::post::readTags(path);
      QVERIFY2(read.has_value(), name);
      QVERIFY2(sameTags(read->tags, post().tags), name);
      QVERIFY(!QFileInfo::exists(owl::library::post::taggingCopyOf(path)));
    }
  }

  // A file TagLib can't read is left as it was, no copy beside it.
  void brokenVideoIsLeftAlone() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("broken.mp4"));
    QByteArray noise(100, Qt::Uninitialized);
    for (char& byte : noise) {
      byte = static_cast<char>(QRandomGenerator::global()->bounded(256));
    }
    {
      QFile file(path);
      QVERIFY(file.open(QIODevice::WriteOnly));
      file.write(noise);
    }
    QVERIFY(!owl::library::post::writeTags(path, post()));
    QCOMPARE(bytesOf(path), noise);
    QVERIFY(!QFileInfo::exists(owl::library::post::taggingCopyOf(path)));
  }
};

QTEST_MAIN(TestTagFile)
#include "tst_tagfile.moc"
