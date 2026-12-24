// SPDX-License-Identifier: BSD-3-Clause
// owl::fileinfo::image: what Exiv2 reads of a picture, and what it adds to
// FFmpeg's reading of a video (the user, 2026-12-24). The pictures are made
// here, their EXIF, IPTC and XMP written by Exiv2 itself.

#include <owl/fileinfo/image/imageinfo.h>
#include <owl/fileinfo/image/imageinfowindowmodel.h>
#include <owl/fileinfo/video/videoinfowindowmodel.h>

#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <exiv2/exiv2.hpp>
#include <optional>
#include <string>
#include <vector>

namespace image = owl::fileinfo::image;
namespace video = owl::fileinfo::video;

namespace {

std::string text(const std::optional<std::string>& value) {
  return value.value_or("-");
}

/** What picture says under key; "-" when nothing. */
std::string detail(const image::ImageInfoData& picture, std::string_view key) {
  const auto at = std::ranges::find(picture.details, key, &image::Detail::key);
  return at == picture.details.end() ? "-" : at->value;
}

}  // namespace

class TestFileInfoImage : public QObject {
  Q_OBJECT

  QTemporaryDir dir_;

  /** A 64x48 JPEG at name, and Exiv2 on it, to write in. */
  Exiv2::Image::UniquePtr made(const QString& name) {
    const QString path = dir_.filePath(name);
    QImage picture(64, 48, QImage::Format_RGB32);
    picture.fill(Qt::darkCyan);
    if (!picture.save(path, "JPEG")) return nullptr;
    auto file = Exiv2::ImageFactory::open(path.toStdString());
    file->readMetadata();
    return file;
  }
  std::string path(const QString& name) const {
    return dir_.filePath(name).toStdString();
  }

 private slots:
  void aPhonesPicture() {
    auto file = made(QStringLiteral("phone.jpg"));
    QVERIFY(file);
    Exiv2::ExifData& exif = file->exifData();
    exif["Exif.Image.Make"] = "OPPO";
    exif["Exif.Image.Model"] = "CPH2727";
    exif["Exif.Image.Orientation"] = std::uint16_t{6};
    exif["Exif.Image.Software"] = "ColorOS";
    exif["Exif.Image.Artist"] = "Ana";
    exif["Exif.Photo.DateTimeOriginal"] = "2026:05:01 10:20:30";
    exif["Exif.Photo.OffsetTimeOriginal"] = "-03:00";
    exif["Exif.Photo.ExposureTime"] = Exiv2::URational(1, 125);
    exif["Exif.Photo.FNumber"] = Exiv2::URational(18, 10);
    exif["Exif.Photo.ISOSpeedRatings"] = std::uint16_t{200};
    exif["Exif.Photo.SceneCaptureType"] = std::uint16_t{0};
    exif["Exif.Photo.Contrast"] = std::uint16_t{0};
    exif["Exif.Photo.DigitalZoomRatio"] = Exiv2::URational(1, 1);
    exif["Exif.GPSInfo.GPSLatitudeRef"] = "S";
    exif["Exif.GPSInfo.GPSLatitude"] = "23/1 33/1 18/10";
    exif["Exif.GPSInfo.GPSLongitudeRef"] = "W";
    exif["Exif.GPSInfo.GPSLongitude"] = "46/1 38/1 0/1";
    exif["Exif.GPSInfo.GPSAltitudeRef"] = "0";
    exif["Exif.GPSInfo.GPSAltitude"] = Exiv2::URational(760, 1);
    file->iptcData()["Iptc.Application2.City"] = "Sao Paulo";
    file->xmpData()["Xmp.dc.subject"] = "a tag";
    file->xmpData()["Xmp.dc.title"] = "Praça";
    file->xmpData()["Xmp.xmp.Rating"] = "4";
    file->writeMetadata();

    const auto picture = image::probe(path(QStringLiteral("phone.jpg")));
    QVERIFY(picture.has_value());
    QCOMPARE(picture->width, std::optional<std::int64_t>(64));
    QCOMPARE(picture->height, std::optional<std::int64_t>(48));
    QCOMPARE(text(picture->maker), "OPPO");
    QCOMPARE(text(picture->model), "CPH2727");
    QCOMPARE(text(picture->orientation), "right, top");
    QCOMPARE(text(picture->taken), "2026-05-01 10:20:30 -03:00");
    QCOMPARE(text(picture->author), "Ana");
    QCOMPARE(text(picture->exposureTime), "1/125 s");
    QCOMPARE(text(picture->aperture), "F1.8");
    QCOMPARE(text(picture->iso), "200");
    QVERIFY(!picture->digitalZoom);  // 1x is no zoom.
    QVERIFY(picture->place.has_value());
    QVERIFY(std::abs(picture->place->latitude + 23.5505) < 1e-4);
    QVERIFY(std::abs(picture->place->longitude + 46.63333) < 1e-4);
    QCOMPARE(picture->altitude, std::optional(760.0));
    QCOMPARE(text(picture->city), "Sao Paulo");
    QCOMPARE(text(picture->media.title), "Praça");
    QCOMPARE(picture->media.rating, std::optional(4));
    QCOMPARE(text(picture->media.creatorTool), "ColorOS");
    // The rest once: not what has a field, nor the tags (readTags()).
    QCOMPARE(text(picture->scene), "Standard");
    QCOMPARE(detail(*picture, "Exif.Photo.SceneCaptureType"), "-");
    QCOMPARE(detail(*picture, "Exif.Photo.Contrast"), "Normal");
    QCOMPARE(detail(*picture, "Exif.Image.Make"), "-");
    QCOMPARE(detail(*picture, "Xmp.dc.subject"), "-");
    for (const image::Detail& one : picture->details) {
      QVERIFY(!one.label.empty() && !one.value.empty());
    }
  }

  void aPlainPictureHasItsSize() {
    QVERIFY(made(QStringLiteral("plain.jpg")));
    const auto picture = image::probe(path(QStringLiteral("plain.jpg")));
    QVERIFY(picture.has_value());
    QCOMPARE(picture->width, std::optional<std::int64_t>(64));
    QVERIFY(!picture->maker && !picture->place && !picture->taken);
  }

  void aCameraWithNoSignalIsNowhere() {
    auto file = made(QStringLiteral("zero.jpg"));
    QVERIFY(file);
    file->exifData()["Exif.GPSInfo.GPSLatitude"] = "0/1 0/1 0/1";
    file->exifData()["Exif.GPSInfo.GPSLongitude"] = "0/1 0/1 0/1";
    file->writeMetadata();
    const auto picture = image::probe(path(QStringLiteral("zero.jpg")));
    QVERIFY(picture.has_value());
    QVERIFY(!picture->place);
  }

  void whatIsNoPictureIsNothing() {
    QFile file(dir_.filePath(QStringLiteral("a.jpg")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("not a picture");
    file.close();
    QVERIFY(!image::probe(path(QStringLiteral("a.jpg"))));
    QVERIFY(!image::probe(path(QStringLiteral("missing.jpg"))));
    QVERIFY(!image::probe("https://example.com/a.jpg"));
  }

  void iso6709() {
    std::optional<double> altitude;
    const auto place = image::placeOf("+37.7749-122.4194+010.500/", &altitude);
    QCOMPARE(place, std::optional(image::Place{.latitude = 37.7749,
                                               .longitude = -122.4194}));
    QCOMPARE(altitude, std::optional(10.5));
    QVERIFY(image::placeOf("-23.5505-046.6333/").has_value());
    for (const char* bad : {"", "+37.7", "37.7-122.4", "+00.0000+000.0000/",
                            "+3746.5-12225.1/", "here"}) {
      QVERIFY2(!image::placeOf(bad), bad);
    }
  }

  // What FFmpeg read of a phone's video, in MP4's small letters or in
  // Matroska's capitals, with Exiv2's word first where both know.
  void aVideosShot() {
    video::VideoInfoData clip;
    clip.tags.others = {{"LOCATION", "-23.5505-046.6333/"},
                        {"com.android.model", "CPH2727"},
                        {"com.android.version", "16"}};
    image::ImageInfoData exiv2;
    exiv2.maker = "OPPO";
    exiv2.details = {{.label = "Version", .value = "16", .key = "a"},
                     {.label = "Starring", .value = "Ana", .key = "b"}};
    const image::ImageInfoData shot = video::shotOf(clip, exiv2);
    QCOMPARE(text(shot.maker), "OPPO");
    QCOMPARE(text(shot.model), "CPH2727");
    QVERIFY(shot.place.has_value());
    // The container's first, and what both have once.
    QCOMPARE(shot.details.size(), std::size_t{2});
    QCOMPARE(shot.details.at(0).key, "com.android.version");
    QCOMPARE(shot.details.at(1).label, "Starring");
    QVERIFY(video::shotOf({}, std::nullopt).details.empty());
  }
};

QTEST_GUILESS_MAIN(TestFileInfoImage)
#include "tst_fileinfoimage.moc"
