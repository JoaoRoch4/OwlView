// SPDX-License-Identifier: BSD-3-Clause

// owl::media::info::InfoReader: a file's URL in, its info window's page
// out, read off the GUI thread. The real files of tests/data/media: a
// video, an MP3 with a cover, a text file and one that isn't there; a
// newer source drops a late answer; the language change words it again.

#include <owl/fileinfo/tags.h>

#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QLocale>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <memory>

#include "infopage.h"
#include "inforeader.h"
#include "mediadb.h"
#include "modalthread.h"
#include "posttags.h"
#include "tagfile.h"

using owl::media::info::InfoPage;
using owl::media::info::InfoPageSection;
using owl::media::info::InfoReader;

namespace {

/** A file of tests/data/media, as the window gets it. */
QUrl media(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral(TESTS_DATA_DIR "/media/") +
                             QLatin1String(name));
}

QStringList titlesOf(const InfoPage& page) {
  QStringList titles;
  for (const InfoPageSection& section : page.sections) {
    titles.append(section.title);
  }
  return titles;
}

const InfoPageSection* sectionNamed(const InfoPage& page,
                                    const QString& title) {
  for (const InfoPageSection& section : page.sections) {
    if (section.title == title) return &section;
  }
  return nullptr;
}

/** The value of the row labelled label in section, or an empty text. */
QString valueOf(const InfoPageSection& section, const QString& label) {
  for (const owl::presentation::ui::InfoRow& row : section.rows) {
    if (row.label == label) return row.value;
  }
  return {};
}

/**
 * A copy of tests/data/tags/name in dir, with a rule34 post's tags
 * written into it as a download writes them; empty when it fails.
 */
QString taggedCopy(const QString& name, const QTemporaryDir& dir) {
  const QString path = dir.filePath(name);
  if (!QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/") + name, path)) {
    return {};
  }
  QFile(path).setPermissions(QFile::ReadOwner | QFile::WriteOwner);
  owl::library::post::PostInfo info;
  info.site = QStringLiteral("rule34");
  info.id = QStringLiteral("19445441");
  info.post = QUrl(QStringLiteral(
      "https://rule34.xxx/index.php?page=post&s=view&id=19445441"));
  info.tags = {{QStringLiteral("creator"), QStringLiteral("some_artist")},
               {QString(), QStringLiteral("solo")}};
  return owl::library::post::writeTags(path, info) ? path : QString();
}

/** The reader on source, once its worker answered. */
bool readsTo(InfoReader& reader, const QUrl& source) {
  reader.setSource(source);
  return QTest::qWaitFor([&reader] { return !reader.busy(); }, 20000);
}

}  // namespace

class TestInfoReader : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    // Exiv2's XMP once, before the workers read (as main() does).
    owl::fileinfo::setUpXmp();
  }

  // A picture, a GIF and a video keeping a post's tags: a Tags section of
  // chips, before File, and the post's page as where the file came from;
  // worded again (a language change), each tag still once.
  void showsTheTagsAFileKeeps_data() {
    QTest::addColumn<QString>("fixture");
    QTest::newRow("jpeg") << QStringLiteral("sample.jpg");
    QTest::newRow("gif") << QStringLiteral("sample.gif");
    QTest::newRow("mp4") << QStringLiteral("sample.mp4");
  }
  void showsTheTagsAFileKeeps() {
    QFETCH(QString, fixture);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = taggedCopy(fixture, dir);
    QVERIFY(!path.isEmpty());
    InfoReader reader;
    QVERIFY(readsTo(reader, QUrl::fromLocalFile(path)));
    const QStringList titles = titlesOf(reader.page());
    const InfoPageSection* tags =
        sectionNamed(reader.page(), QStringLiteral("Tags"));
    QVERIFY2(tags, qPrintable(titles.join(u',')));
    QVERIFY2(tags->chips.contains(QStringLiteral("creator:some_artist")),
             qPrintable(tags->chips.join(u',')));
    QVERIFY(tags->chips.contains(QStringLiteral("solo")));
    QVERIFY(titles.indexOf(QStringLiteral("Tags")) <
            titles.indexOf(QStringLiteral("File")));
    QVERIFY(reader.text().contains(QStringLiteral("id=19445441")));
    QEvent change(QEvent::LanguageChange);
    QCoreApplication::sendEvent(QCoreApplication::instance(), &change);
    QCOMPARE(sectionNamed(reader.page(), QStringLiteral("Tags"))
                 ->chips.count(QStringLiteral("solo")),
             1);
  }

  // The tags the app keeps in its database (a folder's scan, a download)
  // join those inside the file, after them, each pair once.
  void mergesDatabaseTags() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString path = dir.filePath(QStringLiteral("sample.jpg"));
    QVERIFY(
        QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/sample.jpg"), path));
    QFile(path).setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    owl::library::post::PostInfo info;
    info.site = QStringLiteral("rule34");
    info.id = QStringLiteral("1");
    info.tags = {{QStringLiteral("artist"), QStringLiteral("a")}};
    QVERIFY(owl::library::post::writeTags(path, info));
    QVERIFY(
        db.putFileTags(path, 1,
                       {{QStringLiteral("artist"), QStringLiteral("a")},
                        {QStringLiteral("character"), QStringLiteral("b")}}));
    InfoReader reader;
    QVERIFY(readsTo(reader, QUrl::fromLocalFile(path)));
    const InfoPageSection* tags =
        sectionNamed(reader.page(), QStringLiteral("Tags"));
    QVERIFY2(tags, qPrintable(titlesOf(reader.page()).join(u',')));
    QCOMPARE(tags->chips.count(QStringLiteral("artist:a")), 1);
    QVERIFY2(tags->chips.contains(QStringLiteral("character:b")),
             qPrintable(tags->chips.join(u',')));
    QVERIFY(tags->chips.indexOf(QStringLiteral("artist:a")) <
            tags->chips.indexOf(QStringLiteral("character:b")));
  }

  // A file with no tags inside it shows the database's.
  void showsDatabaseTagsAlone() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString path = dir.filePath(QStringLiteral("sample.jpg"));
    QVERIFY(
        QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/sample.jpg"), path));
    QVERIFY(db.putFileTags(
        path, 1, {{QStringLiteral("character"), QStringLiteral("b")}}));
    InfoReader reader;
    QVERIFY(readsTo(reader, QUrl::fromLocalFile(path)));
    const InfoPageSection* tags =
        sectionNamed(reader.page(), QStringLiteral("Tags"));
    QVERIFY2(tags, qPrintable(titlesOf(reader.page()).join(u',')));
    QCOMPARE(tags->chips, QStringList({QStringLiteral("character:b")}));
  }

  // A picture without tags: no Tags section, as before.
  void anUntaggedPictureHasNoTags() {
    InfoReader reader;
    QVERIFY(readsTo(reader, QUrl::fromLocalFile(QStringLiteral(
                                TESTS_DATA_DIR "/tags/sample.png"))));
    QVERIFY(!sectionNamed(reader.page(), QStringLiteral("Tags")));
    QVERIFY(sectionNamed(reader.page(), QStringLiteral("File")));
  }

  // A video: its tags' title, Video, Tracks and File, and the kind.
  void readsAVideo() {
    InfoReader reader;
    QSignalSpy busy(&reader, &InfoReader::busyChanged);
    QVERIFY(readsTo(reader, media("h264_sdr.mp4")));
    // It went busy and came back: the reading was off the GUI thread.
    QCOMPARE(busy.count(), 2);
    QCOMPARE(reader.kind(), InfoReader::Kind::Video);
    const InfoPage page = reader.page();
    QCOMPARE(page.title, QStringLiteral("Test pattern"));
    QVERIFY(page.chips.contains(QStringLiteral("MP4")));
    QVERIFY(page.chips.contains(QStringLiteral("H.264")));
    const QStringList titles = titlesOf(page);
    QVERIFY2(titles.contains(QStringLiteral("Video")),
             qPrintable(titles.join(u',')));
    QVERIFY(titles.contains(QStringLiteral("Tracks")));
    QCOMPARE(titles.back(), QStringLiteral("File"));
    const InfoPageSection* file = sectionNamed(page, QStringLiteral("File"));
    QVERIFY(valueOf(*file, QStringLiteral("Path")).endsWith(u"h264_sdr.mp4"));
    // "Copy all": the title first, the File section in it.
    QVERIFY(reader.text().startsWith(QStringLiteral("Test pattern\n")));
    QVERIFY(reader.text().contains(QStringLiteral("\n\nFile\n")));
  }

  // The MP3's PNG cover is no video: an audio, with its track.
  void readsAnAudioWithACover() {
    InfoReader reader;
    QVERIFY(readsTo(reader, media("cover.mp3")));
    QCOMPARE(reader.kind(), InfoReader::Kind::Audio);
    const InfoPage page = reader.page();
    QCOMPARE(page.title, QStringLiteral("Tone"));
    QVERIFY(!sectionNamed(page, QStringLiteral("Video")));
    const InfoPageSection* tracks =
        sectionNamed(page, QStringLiteral("Tracks"));
    QVERIFY(tracks);
    QVERIFY(!valueOf(*tracks, QStringLiteral("Audio 1")).isEmpty());
  }

  // Text is a plain file: its name and its File section, nothing of
  // FFmpeg's guesses (its tty demuxer claims .txt).
  void readsATextFile() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("notes.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("plain words\n");
    file.close();
    InfoReader reader;
    QVERIFY(readsTo(reader, QUrl::fromLocalFile(path)));
    QCOMPARE(reader.kind(), InfoReader::Kind::File);
    QCOMPARE(reader.page().title, QStringLiteral("notes.txt"));
    QCOMPARE(titlesOf(reader.page()), QStringList{QStringLiteral("File")});
  }

  // A file that isn't there: an empty page, not an error.
  void aMissingFileIsEmpty() {
    InfoReader reader;
    QVERIFY(readsTo(reader, media("does-not-exist.mp4")));
    QCOMPARE(reader.kind(), InfoReader::Kind::File);
    QVERIFY(reader.page().sections.isEmpty());
    QVERIFY(reader.page().title.isEmpty());
    // The window says "Not found", not "Nothing to show".
    QVERIFY(reader.missing());
  }

  // An Android document (content://), which nothing here opens yet: its
  // name and its address, as the old Info showed.
  void aDocumentShowsItsNameAndAddress() {
    InfoReader reader;
    const QUrl document(QStringLiteral(
        "content://com.android.externalstorage.documents/document/"
        "primary%3ADownload%2Fclip.mp4"));
    QVERIFY(readsTo(reader, document));
    QCOMPARE(reader.kind(), InfoReader::Kind::File);
    QVERIFY(!reader.missing());
    QVERIFY(!reader.page().title.isEmpty());
    QVERIFY2(reader.text().contains(QStringLiteral("content://")),
             qPrintable(reader.text()));
  }

  // How the player plays it (MediaInfo's): last, worded again without
  // reading the file again; nothing of it on an empty page.
  void extraSectionsComeLast() {
    InfoReader reader;
    QVERIFY(readsTo(reader, media("cover.mp3")));
    QSignalSpy busy(&reader, &InfoReader::busyChanged);
    reader.setExtra(
        {{.title = QStringLiteral("Playback"),
          .rows = {{.label = QStringLiteral("Audio decoder"),
                    .value = QStringLiteral("Software (FFmpeg)")}}}});
    QCOMPARE(busy.count(), 0);
    const InfoPageSection& last = reader.page().sections.back();
    QCOMPARE(last.title, QStringLiteral("Playback"));
    QCOMPARE(last.peek, QStringLiteral("Software (FFmpeg)"));
    QCOMPARE(valueOf(last, QStringLiteral("Audio decoder")),
             QStringLiteral("Software (FFmpeg)"));
    QVERIFY(reader.text().endsWith(
        QStringLiteral("Playback\nAudio decoder: Software (FFmpeg)")));
    reader.setSource(QUrl());
    QVERIFY(reader.page().sections.isEmpty());
  }

  // No source: nothing read, nothing busy.
  void noSourceIsEmpty() {
    InfoReader reader;
    QVERIFY(readsTo(reader, media("cover.mp3")));
    reader.setSource(QUrl());
    QVERIFY(!reader.busy());
    QVERIFY(reader.page().sections.isEmpty());
  }

  // The technical info (AppInfo): the extra sections are the page, open
  // but for the folded ones, with no file read.
  void aloneTheExtraSectionsAreThePage() {
    InfoReader reader;
    reader.setAlone(true);
    reader.setExtra({{.title = QStringLiteral("Phone"),
                      .rows = {{.label = QStringLiteral("Model"),
                                .value = QStringLiteral("CPH2727")}}},
                     {.title = QStringLiteral("Libraries"),
                      .rows = {{.label = QStringLiteral("opus"),
                                .value = QStringLiteral("1.6.1")},
                               {.label = QStringLiteral("zlib"),
                                .value = QStringLiteral("1.3.2")}},
                      .folded = true}});
    QVERIFY(!reader.busy());
    QCOMPARE(reader.page().sections.size(), 2);
    QVERIFY(reader.page().sections.at(0).open);
    QVERIFY(!reader.page().sections.at(1).open);
    // Closed, a list says how many it has.
    QCOMPARE(reader.page().sections.at(1).peek, QStringLiteral("2"));
    QVERIFY(reader.text().contains(QStringLiteral("Model: CPH2727")));
  }

  // Two sources in a row: the page is the second's, the first's answer
  // dropped though it may come later.
  void aNewerSourceWins() {
    InfoReader reader;
    reader.setSource(media("tracks.mkv"));
    QVERIFY(readsTo(reader, media("cover.mp3")));
    // Let any late answer of the first arrive, then look again.
    QCoreApplication::processEvents();
    QTRY_VERIFY(!reader.busy());
    QCOMPARE(reader.page().title, QStringLiteral("Tone"));
    QCOMPARE(reader.kind(), InfoReader::Kind::Audio);
  }

  // The app's language changed: the page is worded again, not read again.
  void aLanguageChangeWordsAgain() {
    InfoReader reader;
    QVERIFY(readsTo(reader, media("cover.mp3")));
    QSignalSpy page(&reader, &InfoReader::pageChanged);
    QSignalSpy busy(&reader, &InfoReader::busyChanged);
    QEvent change(QEvent::LanguageChange);
    QCoreApplication::sendEvent(QCoreApplication::instance(), &change);
    QCOMPARE(page.count(), 1);
    QCOMPARE(busy.count(), 0);
    QCOMPARE(reader.page().title, QStringLiteral("Tone"));
  }

  // A reader deleted while its worker reads: the answer finds no one, and
  // nothing waits for it.
  void aReaderGoneDropsItsAnswer() {
    auto reader = std::make_unique<InfoReader>();
    reader->setSource(media("tracks.mkv"));
    QVERIFY(reader->busy());
    reader.reset();
    // The worker's answer comes to the application object and is dropped.
    owl::core::ModalThread::finishAll();
    QCoreApplication::processEvents();
  }
};

QTEST_GUILESS_MAIN(TestInfoReader)
#include "tst_inforeader.moc"
