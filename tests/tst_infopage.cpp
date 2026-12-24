// SPDX-License-Identifier: BSD-3-Clause

// The info window's page (owl::media::info::pageOf): what owl-stl's models
// show, worded. Data made by hand, no file: a field shows only when the file
// has it, a section only with one of its fields, and the header, the peeks
// and which sections start open are the prototype's.

#include <owl/fileinfo/file.h>
#include <owl/fileinfo/video/videoinfo.h>

#include <QLocale>
#include <QTest>
#include <chrono>
#include <optional>
#include <string>

#include "infopage.h"
#include "infowriter.h"

namespace fi = owl::fileinfo;
namespace video = owl::fileinfo::video;
using owl::media::info::InfoPage;
using owl::media::info::InfoPageSection;
using owl::media::info::pageOf;

namespace {

using namespace std::chrono_literals;

/** The page's section with this title, or nullptr. */
const InfoPageSection* sectionNamed(const InfoPage& page,
                                    const QString& title) {
  for (const InfoPageSection& section : page.sections) {
    if (section.title == title) return &section;
  }
  return nullptr;
}

/** The row with this label in section, or an empty text. */
QString valueOf(const InfoPageSection& section, const QString& label) {
  for (const owl::presentation::ui::InfoRow& row : section.rows) {
    if (row.label == label) return row.value;
  }
  return {};
}

QStringList labelsOf(const InfoPageSection& section) {
  QStringList labels;
  for (const owl::presentation::ui::InfoRow& row : section.rows) {
    labels.append(row.label);
  }
  return labels;
}

QStringList titlesOf(const InfoPage& page) {
  QStringList titles;
  for (const InfoPageSection& section : page.sections) {
    titles.append(section.title);
  }
  return titles;
}

/** The rule of gold: no empty row, no section without rows or chips. */
bool nothingEmpty(const InfoPage& page) {
  for (const InfoPageSection& section : page.sections) {
    if (section.rows.isEmpty() && section.chips.isEmpty()) return false;
    for (const owl::presentation::ui::InfoRow& row : section.rows) {
      if (row.label.isEmpty() || row.value.isEmpty()) return false;
    }
  }
  return true;
}

fi::FileInfoData textFile() {
  return {
      .name = "notes.txt",
      .folder = "/sdcard/Download",
      .path = "/sdcard/Download/notes.txt",
      .extension = "txt",
      .fileType = std::nullopt,
      .size = 2048,
      .created = std::nullopt,
      .modified = std::chrono::system_clock::now(),
      .accessed = std::nullopt,
      .hidden = std::nullopt,
      .origin = std::nullopt,
  };
}

/** A 4K HDR10 HEVC trailer, two audio tracks and two subtitles. */
video::VideoInfoData hdrTrailer() {
  video::VideoInfoData data;
  data.container.name = "matroska,webm";
  data.container.longName = "Matroska / WebM";
  data.container.duration = 151s;
  data.container.chapters = {
      {.start = 0s, .end = 60s, .title = "Opening"},
      {.start = 60s, .end = 151s, .title = std::nullopt},
  };
  video::VideoStream stream;
  stream.codec = "hevc";
  stream.codecTag = "hvc1";
  stream.profile = "Main 10";
  stream.level = 153;
  stream.width = 3840;
  stream.height = 2160;
  stream.frameRate = fi::Fraction{.num = 24000, .den = 1001};
  stream.colorPrimaries = "bt2020";
  stream.transfer = "smpte2084";
  stream.colorMatrix = "bt2020nc";
  stream.colorRange = video::ColorRange::kLimited;
  stream.hdr.format = video::HdrFormat::kHdr10;
  stream.hdr.masteringDisplay =
      video::MasteringDisplay{.primaries = std::nullopt,
                              .whitePoint = std::nullopt,
                              .minLuminance = 0.005,
                              .maxLuminance = 1000.0};
  stream.hdr.maxCll = 852;
  data.video = stream;
  data.audio = {
      {.index = 1,
       .codec = "eac3",
       .profile = std::nullopt,
       .language = "por",
       .title = std::nullopt,
       .channels = "5.1(side)",
       .sampleRate = 48000,
       .bitRate = std::nullopt,
       .disposition = {.isDefault = true}},
      {.index = 2,
       .codec = "aac",
       .profile = std::nullopt,
       .language = "eng",
       .title = std::nullopt,
       .channels = "stereo",
       .sampleRate = std::nullopt,
       .bitRate = std::nullopt,
       .disposition = {.original = true}},
  };
  data.subtitles = {
      {.index = 3,
       .codec = "subrip",
       .language = "por",
       .title = std::nullopt,
       .disposition = {.forced = true}},
      {.index = 4,
       .codec = "ass",
       .language = "eng",
       .title = std::nullopt,
       .disposition = {}},
  };
  return data;
}

fi::FileInfoData trailerFile() {
  return {
      .name = "mare-alta-trailer.mkv",
      .folder = "/sdcard/Download/Filmes",
      .path = "/sdcard/Download/Filmes/mare-alta-trailer.mkv",
      .extension = "mkv",
      .fileType = "video/x-matroska",
      .size = 4'500'000'000,
      .created = std::nullopt,
      .modified = std::chrono::system_clock::now(),
      .accessed = std::nullopt,
      .hidden = std::nullopt,
      .origin = std::nullopt,
  };
}

fi::MediaInfoData trailerMedia() {
  return {
      .title = "Maré Alta",
      .subtitle = "Trailer oficial",
      .copyright = std::nullopt,
      .rating = std::nullopt,
      .colorLabel = std::nullopt,
      .creatorTool = std::nullopt,
      .comment = std::nullopt,
      .tags = {"cinema", "", "trailer"},
  };
}

}  // namespace

class TestInfoPage : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    // The numbers as an English phone writes them; the texts are the source
    // ones, as no translator is loaded.
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
  }

  /** A file that is not media: its name, its extension, and File, open. */
  void aFileShowsItsFileSection() {
    const InfoPage page = pageOf(textFile());
    QCOMPARE(page.title, QStringLiteral("notes.txt"));
    QCOMPARE(page.chips, QStringList{QStringLiteral("TXT")});
    QCOMPARE(titlesOf(page), QStringList{QStringLiteral("File")});
    const InfoPageSection& file = page.sections.front();
    // The only section opens, though File starts closed in a video's page.
    QVERIFY(file.open);
    QCOMPARE(labelsOf(file),
             (QStringList{QStringLiteral("Size"), QStringLiteral("Folder"),
                          QStringLiteral("Modified"), QStringLiteral("Path")}));
    QCOMPARE(file.peek, QStringLiteral("/sdcard/Download"));
    QVERIFY(page.facts.endsWith(valueOf(file, QStringLiteral("Size"))));
    QVERIFY(nothingEmpty(page));
  }

  /** Hidden only when the file is: "Hidden: no" says nothing. */
  void hiddenShowsOnlyWhenItIs() {
    fi::FileInfoData file = textFile();
    QVERIFY(valueOf(pageOf(file).sections.front(), QStringLiteral("Hidden"))
                .isEmpty());
    file.hidden = true;
    QCOMPARE(valueOf(pageOf(file).sections.front(), QStringLiteral("Hidden")),
             QStringLiteral("Yes"));
  }

  /** Nothing known: no header, no section. */
  void anEmptyVideoShowsNothing() {
    const InfoPage page = pageOf({}, {}, owl::fileinfo::video::VideoInfoData{});
    QVERIFY(page.title.isEmpty());
    QVERIFY(page.facts.isEmpty());
    QVERIFY(page.chips.isEmpty());
    QVERIFY(page.sections.isEmpty());
  }

  /** The prototype's trailer: the header, the sections, their peeks. */
  void aVideoShowsItsSections() {
    const InfoPage page = pageOf(trailerFile(), trailerMedia(), hdrTrailer());
    QCOMPARE(page.title, QStringLiteral("Maré Alta"));
    QCOMPARE(page.subtitle, QStringLiteral("Trailer oficial"));
    QVERIFY2(page.facts.startsWith(
                 QStringLiteral("02:31 · 3840 × 2160 · 23.976 fps · ")),
             qPrintable(page.facts));
    QCOMPARE(page.chips,
             (QStringList{QStringLiteral("MKV"), QStringLiteral("HDR10"),
                          QStringLiteral("HEVC")}));
    QCOMPARE(
        titlesOf(page),
        (QStringList{QStringLiteral("Video"), QStringLiteral("Color and HDR"),
                     QStringLiteral("Tracks"), QStringLiteral("Container"),
                     QStringLiteral("Tags"), QStringLiteral("File")}));
    QVERIFY(nothingEmpty(page));

    const InfoPageSection* videoSection =
        sectionNamed(page, QStringLiteral("Video"));
    QVERIFY(videoSection->open);
    QCOMPARE(videoSection->peek, QStringLiteral("HEVC · 4K"));
    QCOMPARE(valueOf(*videoSection, QStringLiteral("Codec")),
             QStringLiteral("HEVC"));
    QCOMPARE(valueOf(*videoSection, QStringLiteral("Level")),
             QStringLiteral("5.1"));
    QCOMPARE(valueOf(*videoSection, QStringLiteral("Frame rate")),
             QStringLiteral("23.976 fps"));

    const InfoPageSection* color =
        sectionNamed(page, QStringLiteral("Color and HDR"));
    QVERIFY(!color->open);
    QCOMPARE(color->peek, QStringLiteral("HDR10 · BT.2020 · PQ"));
    QCOMPARE(valueOf(*color, QStringLiteral("Matrix")),
             QStringLiteral("BT.2020 non-constant"));
    QCOMPARE(valueOf(*color, QStringLiteral("Range")),
             QStringLiteral("Limited (TV)"));
    QCOMPARE(valueOf(*color, QStringLiteral("Mastering")),
             QStringLiteral("0.005–1,000 nits"));
    QCOMPARE(valueOf(*color, QStringLiteral("MaxCLL")),
             QStringLiteral("852 nits"));

    const InfoPageSection* tracks =
        sectionNamed(page, QStringLiteral("Tracks"));
    QVERIFY(tracks->open);
    QCOMPARE(labelsOf(*tracks),
             (QStringList{QStringLiteral("Audio 1"), QStringLiteral("Audio 2"),
                          QStringLiteral("Subtitle 1"),
                          QStringLiteral("Subtitle 2")}));
    QCOMPARE(tracks->peek, QStringLiteral("2 audio · 2 subtitle(s)"));
    QCOMPARE(valueOf(*tracks, QStringLiteral("Audio 1")),
             QStringLiteral("Português · E-AC-3 5.1 · 48 kHz · default"));
    QCOMPARE(valueOf(*tracks, QStringLiteral("Subtitle 1")),
             QStringLiteral("Português · SubRip · forced"));

    const InfoPageSection* container =
        sectionNamed(page, QStringLiteral("Container"));
    QVERIFY(!container->open);
    QCOMPARE(container->peek, QStringLiteral("Matroska / WebM · 2 chapter(s)"));
    QCOMPARE(valueOf(*container, QStringLiteral("Chapter 1")),
             QStringLiteral("00:00–01:00 · Opening"));
    QCOMPARE(valueOf(*container, QStringLiteral("Chapter 2")),
             QStringLiteral("01:00–02:31"));

    const InfoPageSection* tags = sectionNamed(page, QStringLiteral("Tags"));
    QVERIFY(tags->rows.isEmpty());
    QCOMPARE(tags->chips, (QStringList{QStringLiteral("cinema"),
                                       QStringLiteral("trailer")}));
    QCOMPARE(tags->peek, QStringLiteral("2 tag(s)"));

    const InfoPageSection* file = sectionNamed(page, QStringLiteral("File"));
    QVERIFY(!file->open);
    QCOMPARE(file->peek, QStringLiteral("/sdcard/Download/Filmes"));
    // The type comes with the header, and is the File section's last row.
    QCOMPARE(file->rows.back().label, QStringLiteral("File type"));
    QCOMPARE(file->rows.back().value, QStringLiteral("video/x-matroska"));
  }

  /** Without a picture stream, no Video and no Color section. */
  void audioOnlyHasNoVideoSection() {
    video::VideoInfoData data = hdrTrailer();
    data.video.reset();
    const InfoPage page = pageOf(trailerFile(), trailerMedia(), data);
    QVERIFY(!sectionNamed(page, QStringLiteral("Video")));
    QVERIFY(!sectionNamed(page, QStringLiteral("Color and HDR")));
    QCOMPARE(page.chips, QStringList{QStringLiteral("MKV")});
    QVERIFY(nothingEmpty(page));
  }

  /** "Copy all": the header's lines, then each section, closed too. */
  void textHasEveryBlock() {
    InfoPage page;
    page.title = QStringLiteral("Trailer");
    page.facts = QStringLiteral("02:31 · 3840 × 2160");
    page.chips = {QStringLiteral("MKV"), QStringLiteral("HEVC")};
    InfoPageSection video;
    video.title = QStringLiteral("Video");
    video.rows = {
        {.label = QStringLiteral("Codec"), .value = QStringLiteral("HEVC")},
        {.label = QStringLiteral("Frame rate"),
         .value = QStringLiteral("23.976 fps")}};
    InfoPageSection tags;
    tags.title = QStringLiteral("Tags");
    tags.chips = {QStringLiteral("cinema"), QStringLiteral("4k")};
    page.sections = {video, tags};
    QCOMPARE(owl::media::info::textOf(page),
             QStringLiteral("Trailer\n02:31 · 3840 × 2160\nMKV · HEVC\n\n"
                            "Video\nCodec: HEVC\nFrame rate: 23.976 fps\n\n"
                            "Tags\ncinema, 4k"));
  }

  /** Nothing read: nothing to copy. */
  void anEmptyPageIsNoText() {
    QVERIFY(owl::media::info::textOf(InfoPage{}).isEmpty());
  }

  // A picture: its camera, its place, and all else folded, each in its own
  // words (the user, 2026-12-24).
  void aPicturesPage() {
    namespace image = owl::fileinfo::image;
    image::ImageInfoData picture;
    picture.width = 4000;
    picture.height = 3000;
    picture.taken = "2026-05-01 10:20:30 -03:00";
    picture.model = "CPH2727";
    picture.exposureTime = "1/125 s";
    picture.place = image::Place{.latitude = -23.5505, .longitude = -46.63333};
    picture.altitude = 760;
    picture.details = {{.label = "Scene %1", .value = "Standard", .key = "a"},
                       {.label = "Exif Version", .value = "2.32", .key = "b"}};
    owl::fileinfo::FileInfoData file;
    file.name = "IMG.jpg";
    const InfoPage page = pageOf(file, picture.media, picture);
    QStringList titles;
    for (const InfoPageSection& one : page.sections) titles.append(one.title);
    QCOMPARE(titles,
             (QStringList{"Picture", "Camera", "Place", "All metadata"}));
    QCOMPARE(valueOf(page.sections.at(0), QStringLiteral("Resolution")),
             QStringLiteral("4000 × 3000"));
    const QString taken = valueOf(page.sections.at(0), QStringLiteral("Taken"));
    QVERIFY2(taken.endsWith(QStringLiteral(" -03:00")), qPrintable(taken));
    QVERIFY(!taken.contains(QStringLiteral("2026-05-01")));
    QCOMPARE(page.sections.at(1).peek, QStringLiteral("CPH2727 · 1/125 s"));
    QCOMPARE(valueOf(page.sections.at(2), QStringLiteral("Coordinates")),
             QStringLiteral("-23.55050, -46.63333"));
    QCOMPARE(valueOf(page.sections.at(2), QStringLiteral("Altitude")),
             QStringLiteral("760 m"));
    // The labels are the file's: a %1 in one is text.
    QCOMPARE(valueOf(page.sections.at(3), QStringLiteral("Scene %1")),
             QStringLiteral("Standard"));
    QVERIFY(!page.sections.at(3).open);
    QVERIFY(page.sections.at(3).peek.startsWith(QLatin1Char('2')));
  }

  // A phone's video says its camera and place too.
  void aVideosShotIsOnItsPage() {
    owl::fileinfo::image::ImageInfoData shot;
    shot.maker = "OPPO";
    const InfoPage page = pageOf({}, {}, {}, shot);
    QCOMPARE(page.sections.size(), 1);
    QCOMPARE(page.sections.front().title, QStringLiteral("Camera"));
  }
};

QTEST_GUILESS_MAIN(TestInfoPage)
#include "tst_infopage.moc"
