// SPDX-License-Identifier: BSD-3-Clause

// owl::fileinfo::readTags(), the one tag reader (owl-stl), against the
// app's writeTags(): every format the app writes tags into is written by
// the real writeTags() and read back by owl-stl, namespaced tags included,
// exactly as the app's own readTags() reads it. Then what keeps the two in
// step (the formats by extension, the namespaces, the XMP namespace), the
// keywords another app writes, the files with nothing to read, and the
// tags into the info window (addTags()).

#include <owl/fileinfo/file.h>
#include <owl/fileinfo/tags.h>

#include <QByteArray>
#include <QFile>
#include <QList>
#include <QRandomGenerator>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "posttags.h"
#include "tagfile.h"
#include "webaddresses.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace fi = owl::fileinfo;
namespace post = owl::library::post;

namespace {

/** A fixture of tests/data/tags copied into dir, to be written. */
QString copyFixture(const QString& name, const QTemporaryDir& dir) {
  const QString to = dir.filePath(name);
  QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/") + name, to);
  QFile(to).setPermissions(QFile::ReadOwner | QFile::WriteOwner);
  return to;
}

/** path as the file system has its bytes, as the InfoReader passes it. */
std::string location(const QString& path) {
  return QFile::encodeName(path).toStdString();
}

/** bytes into a new file at path. */
bool writeFile(const QString& path, const QByteArray& bytes) {
  QFile file(path);
  return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

/**
 * A post as gallery-dl's metadata gives it (rule34's, 19445441), with the
 * tags a reader could get wrong: re:zero is a general tag though it has a
 * colon, none is a tag though owl-stl drops it as an "unknown" word
 * elsewhere, a comma and a backslash (Matroska's KEYWORDS escape them),
 * a name beyond ASCII, and the boards' punctuation (the tag search needs
 * dy.jpeg_(gmmarady)_(artist) intact; :3 is general, its colon first).
 */
post::PostInfo aPost() {
  post::PostInfo info;
  info.site = QStringLiteral("rule34");
  info.id = QStringLiteral("19445441");
  info.post = QUrl(QStringLiteral(
      "https://rule34.xxx/index.php?page=post&s=view&id=19445441"));
  info.source = QUrl(QStringLiteral("https://x.com/someone/status/1"));
  info.md5 = QStringLiteral("e1f777e9f979b6b26ee3513936a012b8");
  info.tags = {
      {QStringLiteral("creator"), QStringLiteral("some_artist")},
      {QStringLiteral("creator"),
       QStringLiteral("dy.jpeg_(gmmarady)_(artist)")},
      {QStringLiteral("character"), QStringLiteral("air_shakur_(umamusume)")},
      {QString(), QStringLiteral(":3")},
      {QString(), QStringLiteral("!?")},
      {QStringLiteral("series"), QStringLiteral("umamusume")},
      {QStringLiteral("meta"), QStringLiteral("sfw")},
      {QString(), QStringLiteral("landscape")},
      {QString(), QStringLiteral("re:zero")},
      {QString(), QStringLiteral("none")},
      {QString(), QStringLiteral("comma,_and_back\\slash")},
      {QStringLiteral("character"), QStringLiteral("ação_日本")},
      {QStringLiteral("rating"), QStringLiteral("questionable")}};
  return info;
}

/** Tags as "ns|name" lines, the namespace apart, for QCOMPARE. */
QStringList linesOf(const std::vector<fi::Tag>& tags) {
  QStringList lines;
  for (const fi::Tag& tag : tags) {
    lines.append(QString::fromStdString(tag.ns) + QLatin1Char('|') +
                 QString::fromStdString(tag.name));
  }
  return lines;
}
QStringList linesOf(const QList<post::PostTag>& tags) {
  QStringList lines;
  for (const post::PostTag& tag : tags) {
    lines.append(tag.ns + QLatin1Char('|') + tag.name);
  }
  return lines;
}

QStringList sorted(QStringList lines) {
  lines.sort();
  return lines;
}

/** An optional text as a QString; empty when there is none. */
QString textOf(const std::optional<std::string>& value) {
  return value ? QString::fromStdString(*value) : QString();
}

/** The app's TagFormat as owl-stl's. */
fi::TagFormat asStl(post::TagFormat format) {
  switch (format) {
    case post::TagFormat::kMp4:
      return fi::TagFormat::kMp4;
    case post::TagFormat::kMatroska:
      return fi::TagFormat::kMatroska;
    case post::TagFormat::kXmpInside:
      return fi::TagFormat::kXmpInside;
    case post::TagFormat::kGif:
      return fi::TagFormat::kGif;
    case post::TagFormat::kXmpSidecar:
      return fi::TagFormat::kXmpSidecar;
    case post::TagFormat::kNone:
      break;
  }
  return fi::TagFormat::kNone;
}

/** An XMP packet with keywords another app (digiKam, Lightroom) wrote. */
QByteArray anotherAppsPacket() {
  return QByteArrayLiteral(
      "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\">"
      "<rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">"
      "<rdf:Description rdf:about=\"\""
      " xmlns:dc=\"http://purl.org/dc/elements/1.1/\">"
      "<dc:subject><rdf:Bag>"
      "<rdf:li>sunset</rdf:li><rdf:li>series:holiday</rdf:li>"
      "</rdf:Bag></dc:subject>"
      "<dc:source>https://example.org/post/1</dc:source>"
      "</rdf:Description></rdf:RDF></x:xmpmeta>");
}

}  // namespace

class TestFileInfoTags : public QObject {
  Q_OBJECT

 private slots:
  // The real writeTags(), then owl-stl: every field back, the tags with
  // their namespaces, in the order the app's own reader reads them.
  void roundTrip_data() {
    QTest::addColumn<QString>("fixture");
    for (const char* name :
         {"sample.mp4", "sample.webm", "sample.jpg", "sample.png",
          "sample.webp", "sample.tiff", "sample.gif", "sample.avif"}) {
      QTest::newRow(name) << QString::fromLatin1(name);
    }
  }
  void roundTrip() {
    QFETCH(QString, fixture);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = copyFixture(fixture, dir);
    const post::PostInfo written = aPost();
    QVERIFY(post::writeTags(path, written));

    const std::optional<fi::TagData> read = fi::readTags(location(path));
    QVERIFY(read.has_value());
    QCOMPARE(sorted(linesOf(read->tags)), sorted(linesOf(written.tags)));
    QCOMPARE(textOf(read->post), written.post.toString(QUrl::FullyEncoded));
    QCOMPARE(textOf(read->source), written.source.toString(QUrl::FullyEncoded));
    QCOMPARE(textOf(read->md5), written.md5);
    QCOMPARE(textOf(read->site), written.site);
    QCOMPARE(textOf(read->id), written.id);

    const std::optional<post::PostInfo> app = post::readTags(path);
    QVERIFY(app.has_value());
    QCOMPARE(linesOf(read->tags), linesOf(app->tags));
  }

  // The sidecar is where writeTags() put it: `<file>.xmp`.
  void sidecarBesideTheFile() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = copyFixture(QStringLiteral("sample.avif"), dir);
    QVERIFY(post::writeTags(path, aPost()));
    QCOMPARE(fi::sidecarOf(location(path)), location(path) + ".xmp");
    QVERIFY(QFile::exists(
        QFile::decodeName(fi::sidecarOf(location(path)).c_str())));
  }

  // "ns:name" splits only for the five namespaces, as the app's
  // postTagFromText(); text() gives the same text back.
  void tagTexts() {
    for (const char* text :
         {"creator:some_artist", "series:umamusume", "character:a_b",
          "meta:sfw", "rating:safe", "re:zero", ":zero", "Creator:x",
          "species:cat", "meta:", "none", "a:b:c", "creator:x:y", "",
          "creator:dy.jpeg_(gmmarady)_(artist)", "dy.jpeg_(gmmarady)_(artist)",
          ":3", "!?"}) {
      const fi::Tag tag = fi::tagFromText(text);
      QCOMPARE(linesOf(std::vector<fi::Tag>{tag}),
               linesOf(QList<post::PostTag>{
                   post::postTagFromText(QString::fromUtf8(text))}));
      QCOMPARE(tag.text(), std::string(text));
    }
    QCOMPARE(fi::tagFromText("re:zero").ns, std::string());
    QCOMPARE(fi::tagFromText("creator:some_artist").ns, std::string("creator"));
    // The boards' punctuation stays in the name, byte for byte.
    const fi::Tag punctuated =
        fi::tagFromText("creator:dy.jpeg_(gmmarady)_(artist)");
    QCOMPARE(punctuated.ns, std::string("creator"));
    QCOMPARE(punctuated.name, std::string("dy.jpeg_(gmmarady)_(artist)"));
    QCOMPARE(fi::tagFromText(":3").ns, std::string());
  }

  // The namespaces are the app's: each splits there too.
  void namespacesAsTheApp() {
    for (const std::string_view ns : fi::kTagNamespaces) {
      const QString text = QString::fromUtf8(ns.data(), qsizetype(ns.size())) +
                           QStringLiteral(":x");
      QCOMPARE(post::postTagFromText(text).ns,
               QString::fromUtf8(ns.data(), qsizetype(ns.size())));
    }
  }

  // Matroska's KEYWORDS: commas apart, \, and \\ inside a name.
  void keywords() {
    QCOMPARE(fi::tagsOfKeywords("a\\,b, c\\\\d, e"),
             (std::vector<std::string>{"a,b", "c\\d", "e"}));
    QCOMPARE(fi::tagsOfKeywords("x,,y"),
             (std::vector<std::string>{"x", "", "y"}));
    QCOMPARE(fi::tagsOfKeywords(" spaced , out "),
             (std::vector<std::string>{"spaced", "out"}));
    QCOMPARE(fi::tagsOfKeywords("trailing, "),
             (std::vector<std::string>{"trailing"}));
    QCOMPARE(fi::tagsOfKeywords(""), (std::vector<std::string>{}));
    QCOMPARE(
        fi::tagsOfKeywords("dy.jpeg_(gmmarady)_(artist), :3, !?"),
        (std::vector<std::string>{"dy.jpeg_(gmmarady)_(artist)", ":3", "!?"}));
  }

  // Each extension keeps its tags where the app writes them.
  void formatsAsTheApp() {
    for (const char* name :
         {"a.mp4",    "/a/b.MP4", "b.m4v",  "b.mov",  "b.webm", "b.mkv",
          "b.jpg",    "b.JPEG",   "b.png",  "b.webp", "b.tif",  "b.tiff",
          "b.gif",    "b.avif",   "b.heif", "b.heic", "b.jxl",  "b.bmp",
          "b.tga",    "b.ico",    "b.txt",  "b.mp3",  "noext",  "/dir.mp4/file",
          "b.tar.gz", "b.mp4.xmp"}) {
      const QString path = QString::fromUtf8(name);
      QCOMPARE(fi::tagFormatOf(name), asStl(post::tagFormatOf(path)));
    }
  }

  // owl-stl writes the app's XMP namespace with the app's text and prefix.
  void xmpNamespaceAsTheApp() {
    const QString ns = QString::fromUtf8(
        fi::kOwlXmpNamespace.data(), qsizetype(fi::kOwlXmpNamespace.size()));
    QCOMPARE(ns, QStringLiteral(OWL_XMP_NAMESPACE));
    const QByteArray declaration =
        QByteArrayLiteral("xmlns:") +
        QByteArray(fi::kOwlXmpPrefix.data(),
                   qsizetype(fi::kOwlXmpPrefix.size())) +
        QByteArrayLiteral("=\"") + ns.toUtf8() + QByteArrayLiteral("\"");
    QVERIFY2(post::xmpPacket(aPost()).contains(declaration),
             declaration.constData());
  }

  // Keywords another app wrote (dc:subject, the post in dc:source, no
  // qtmp: at all) are read the same way.
  void anotherAppsKeywords() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("photo.heic"));
    QVERIFY(writeFile(path, QByteArray()));
    QVERIFY(writeFile(path + QStringLiteral(".xmp"), anotherAppsPacket()));
    const std::optional<fi::TagData> read = fi::readTags(location(path));
    QVERIFY(read.has_value());
    QCOMPARE(linesOf(read->tags),
             (QStringList{QStringLiteral("|sunset"),
                          QStringLiteral("series|holiday")}));
    QCOMPARE(textOf(read->post), QStringLiteral("https://example.org/post/1"));
    QCOMPARE(textOf(read->md5), QString());
  }

  // Nothing kept, nothing read, and nothing thrown: a file without tags, a
  // missing sidecar, noise in a known format, a missing file, a link, a
  // format that takes no tags.
  void nothingToRead() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    for (const char* name :
         {"sample.mp4", "sample.webm", "sample.jpg", "sample.png",
          "sample.webp", "sample.tiff", "sample.gif", "sample.avif"}) {
      const QString path = copyFixture(QString::fromLatin1(name), dir);
      QVERIFY2(!fi::readTags(location(path)).has_value(), name);
    }
    QByteArray noise(4096, Qt::Uninitialized);
    for (char& byte : noise) {
      byte = static_cast<char>(QRandomGenerator::global()->bounded(256));
    }
    for (const char* name : {"broken.mp4", "broken.webm", "broken.jpg",
                             "broken.gif", "broken.avif"}) {
      const QString path = dir.filePath(QString::fromLatin1(name));
      QVERIFY(writeFile(path, noise));
      QVERIFY2(!fi::readTags(location(path)).has_value(), name);
    }
    // Noise in a sidecar too.
    QVERIFY(writeFile(dir.filePath(QStringLiteral("broken.avif.xmp")), noise));
    QVERIFY(!fi::readTags(location(dir.filePath(QStringLiteral("broken.avif"))))
                 .has_value());
    QVERIFY(!fi::readTags(location(dir.filePath(QStringLiteral("gone.mp4"))))
                 .has_value());
    QVERIFY(!fi::readTags("https://example.org/a.mp4").has_value());
    QVERIFY(!fi::readTags("").has_value());
    const QString text = dir.filePath(QStringLiteral("notes.txt"));
    QVERIFY(writeFile(text, QByteArrayLiteral("creator:someone")));
    QVERIFY(!fi::readTags(location(text)).has_value());
  }

  // A GIF cut before its trailer is no GIF, for the app's reader too.
  void cutGifIsNotRead() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = copyFixture(QStringLiteral("sample.gif"), dir);
    QVERIFY(post::writeTags(path, aPost()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray whole = file.readAll();
    file.close();
    QVERIFY(writeFile(path, whole.left(whole.size() - 1)));
    QVERIFY(!fi::readTags(location(path)).has_value());
    QVERIFY(!post::readTags(path).has_value());
  }

  // What the info window shows: each tag's text once, after what it had;
  // the post's page as the origin, unless the file has one.
  void addTagsToTheWindow() {
    fi::TagData data;
    data.tags = {{.ns = "creator", .name = "a"},
                 {.ns = "", .name = "b"},
                 {.ns = "", .name = "b"}};
    data.post = "https://example.org/post/2";
    fi::FileInfoData file;
    fi::MediaInfoData media;
    media.tags = {"b"};
    fi::addTags(data, file, media);
    QCOMPARE(media.tags, (std::vector<std::string>{"b", "creator:a"}));
    QCOMPARE(file.origin.value_or(""),
             std::string("https://example.org/post/2"));

    fi::FileInfoData link;
    link.origin = "https://example.org/a.mp4";
    fi::addTags(data, link, media);
    QCOMPARE(link.origin.value_or(""),
             std::string("https://example.org/a.mp4"));
    QCOMPARE(media.tags, (std::vector<std::string>{"b", "creator:a"}));
  }
};

QTEST_MAIN(TestFileInfoTags)
#include "tst_fileinfotags.moc"
