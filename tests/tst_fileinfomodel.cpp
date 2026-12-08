// SPDX-License-Identifier: BSD-3-Clause

// owl-stl::fileinfo's window models (FileInfoWindowModel,
// MediaInfoWindowModel, video::VideoInfoWindowModel) through a UI that only
// records what it is asked to draw: a field shows only when the file has
// it, and a section opens only when one of its fields is there.

#include <stl/fileinfo/fileinfowindowmodel.h>
#include <stl/fileinfo/video/videoinfowindowmodel.h>

#include <QTest>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace fi = stl::fileinfo;
namespace video = stl::fileinfo::video;

namespace {

/** One section as the UI got it: which, and its fields in order. */
struct Drawn {
  fi::Section section = fi::Section::kHeader;
  std::vector<fi::Field> fields;
};

/** The UI's three hooks, recording. */
template <typename Model>
class Recorder : public Model {
 public:
  using Model::Model;

  std::vector<Drawn> drawn;

  [[nodiscard]] bool hasSection(fi::Section section) const {
    return std::ranges::any_of(
        drawn, [section](const Drawn& d) { return d.section == section; });
  }
  [[nodiscard]] bool hasField(fi::Field field) const {
    return std::ranges::any_of(drawn, [field](const Drawn& d) {
      return std::ranges::find(d.fields, field) != d.fields.end();
    });
  }
  [[nodiscard]] long count(fi::Field field) const {
    long n = 0;
    for (const Drawn& d : drawn) n += std::ranges::count(d.fields, field);
    return n;
  }
  /** No section was opened and left empty. */
  [[nodiscard]] bool noEmptySection() const {
    return std::ranges::none_of(
        drawn, [](const Drawn& d) { return d.fields.empty(); });
  }

 protected:
  void BeginSection(fi::Section section) override {
    drawn.push_back({.section = section, .fields = {}});
  }
  void EndSection() override {}
  void ShowField(fi::Field field, const fi::FieldValue& /*value*/) override {
    // A Show*() called on its own, outside Show(): a section of its own.
    if (drawn.empty()) drawn.push_back({});
    drawn.back().fields.push_back(field);
  }
};

std::string media(const char* name) {
  return std::string(TESTS_DATA_DIR) + "/media/" + name;
}

/** A video file's model, as the app makes one. */
Recorder<video::VideoInfoWindowModel> videoModel(const char* name) {
  const std::string path = media(name);
  std::optional<fi::FileInfoData> file = fi::readFile(path);
  std::optional<video::VideoInfoData> info = video::probe(path);
  if (!file || !info) qFatal("can't read %s", name);
  fi::MediaInfoData shared = video::mediaInfoOf(*info);
  return Recorder<video::VideoInfoWindowModel>(
      std::move(*file), std::move(shared), std::move(*info));
}

}  // namespace

class TestFileInfoModel : public QObject {
  Q_OBJECT

 private slots:
  // A plain file: the header and File, nothing of media.
  void plainFile() {
    fi::FileInfoData file;
    file.name = "notes.txt";
    file.folder = "/docs";
    file.path = "/docs/notes.txt";
    file.extension = "txt";
    file.size = 120;
    Recorder<fi::FileInfoWindowModel> model(std::move(file));
    // Title, type and extension; size, folder and path.
    QCOMPARE(model.Show(), 6);
    QVERIFY(model.hasSection(fi::Section::kHeader));
    QVERIFY(model.hasSection(fi::Section::kFile));
    QVERIFY(!model.hasField(fi::Field::kHidden));
    QVERIFY(!model.hasField(fi::Field::kModDate));
    QVERIFY(model.noEmptySection());
  }

  // "Hidden: no" is no information; a file with nothing but that has no
  // File section at all.
  void hiddenOnlyWhenHidden() {
    fi::FileInfoData dot;
    dot.name = ".profile";
    dot.hidden = true;
    Recorder<fi::FileInfoWindowModel> shown(std::move(dot));
    shown.Show();
    QVERIFY(shown.hasField(fi::Field::kHidden));

    fi::FileInfoData plain;
    plain.name = "a";
    plain.hidden = false;
    Recorder<fi::FileInfoWindowModel> not_hidden(std::move(plain));
    not_hidden.Show();
    QVERIFY(!not_hidden.hasField(fi::Field::kHidden));
    QVERIFY(!not_hidden.hasSection(fi::Section::kFile));
  }

  // A rating of 0 is "no rating" in every format.
  void ratingZeroIsNone() {
    fi::FileInfoData file;
    file.name = "a.jpg";
    fi::MediaInfoData shared;
    shared.rating = 0;
    Recorder<fi::MediaInfoWindowModel> model(std::move(file),
                                             std::move(shared));
    model.ShowRating();
    QVERIFY(!model.hasField(fi::Field::kRating));
  }

  // The bare MP4: no tags, no tracks, no comment, no movie section.
  void bareVideo() {
    auto model = videoModel("bare.mp4");
    QVERIFY(model.Show() > 0);
    QVERIFY(model.hasSection(fi::Section::kVideo));
    QVERIFY(model.hasSection(fi::Section::kFile));
    QVERIFY(!model.hasSection(fi::Section::kTracks));
    QVERIFY(!model.hasSection(fi::Section::kMovie));
    QVERIFY(!model.hasSection(fi::Section::kComment));
    QVERIFY(!model.hasSection(fi::Section::kTags));
    QVERIFY(!model.hasField(fi::Field::kHdrFormat));
    QVERIFY(!model.hasField(fi::Field::kRotation));
    QVERIFY(model.noEmptySection());
  }

  // The tagged MP4: its title in the header, the artist in Movie, the
  // comment in its own section.
  void taggedVideo() {
    auto model = videoModel("h264_sdr.mp4");
    model.Show();
    QVERIFY(model.hasField(fi::Field::kTitle));
    QVERIFY(model.hasSection(fi::Section::kMovie));
    QVERIFY(model.hasField(fi::Field::kArtist));
    QVERIFY(model.hasField(fi::Field::kCopyright));
    QVERIFY(model.hasSection(fi::Section::kComment));
    QCOMPARE(model.count(fi::Field::kAudioTrack), 1L);
    QVERIFY(model.noEmptySection());
  }

  // The tracks MKV: each track and chapter is one field.
  void tracksAndChapters() {
    auto model = videoModel("tracks.mkv");
    model.Show();
    QCOMPARE(model.count(fi::Field::kAudioTrack), 2L);
    QCOMPARE(model.count(fi::Field::kSubtitleTrack), 2L);
    QCOMPARE(model.count(fi::Field::kChapter), 2L);
    QCOMPARE(model.count(fi::Field::kAttachment), 1L);
    QVERIFY(model.noEmptySection());
  }

  // Show() always starts with the header, and the File section is last.
  void order() {
    auto model = videoModel("tracks.mkv");
    model.Show();
    QVERIFY(!model.drawn.empty());
    QVERIFY(model.drawn.front().section == fi::Section::kHeader);
    QVERIFY(model.drawn.back().section == fi::Section::kFile);
  }
};

QTEST_MAIN(TestFileInfoModel)
#include "tst_fileinfomodel.moc"
