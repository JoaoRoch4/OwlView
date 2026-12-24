// SPDX-License-Identifier: BSD-3-Clause

#include <owl/image/image.h>
#include <owl/texture/texture.h>

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QSize>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <bit>
#include <cstddef>
#include <optional>
#include <span>

#include "thumbpages.h"

// The thumbnails' pages on disk (AutorTodo, 2026-11-28: "as thumbs
// comprimidas e raw devem ser preservadas, não uma substituir a outra"):
// the plain and the compressed page of a source live side by side, and the
// option picks which is read first.
class TestThumbPages : public QObject {
  Q_OBJECT

  static QByteArray read(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }

 private slots:
  void aPageIsNamedByKeyLevelAndFormat() {
    QCOMPARE(owl::media::thumbs::thumbpages::path(
                 QStringLiteral("/c"), QStringLiteral("ab"), 256, true),
             QStringLiteral("/c/ab-256.webp"));
    QCOMPARE(owl::media::thumbs::thumbpages::path(
                 QStringLiteral("/c"), QStringLiteral("ab"), 128, false),
             QStringLiteral("/c/ab-128.bmp"));
  }

  // Making the compressed page keeps the plain one, and the other way.
  void theTwoFormatsLiveSideBySide() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString bmp = owl::media::thumbs::thumbpages::path(
        dir.path(), QStringLiteral("k"), 640, false);
    const QString webp = owl::media::thumbs::thumbpages::path(
        dir.path(), QStringLiteral("k"), 640, true);
    QVERIFY(
        owl::media::thumbs::thumbpages::write(bmp, QByteArrayLiteral("plain")));
    QVERIFY(owl::media::thumbs::thumbpages::write(webp,
                                                  QByteArrayLiteral("small")));
    QVERIFY(QFileInfo::exists(bmp));
    QVERIFY(QFileInfo::exists(webp));
    // Made again in one format: the other stays as it was.
    QVERIFY(owl::media::thumbs::thumbpages::write(
        bmp, QByteArrayLiteral("plain 2")));
    QCOMPARE(read(bmp), QByteArrayLiteral("plain 2"));
    QCOMPARE(read(webp), QByteArrayLiteral("small"));
    QVERIFY(!QFileInfo::exists(bmp + QStringLiteral(".part")));
    QVERIFY(!owl::media::thumbs::thumbpages::write(webp, QByteArray()));
    QCOMPARE(read(webp), QByteArrayLiteral("small"));
  }

  // The option's format is read first; the other's while it lacks one;
  // nothing when neither is there.
  void theOptionsFormatIsReadFirst() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString key = QStringLiteral("k");
    QVERIFY(owl::media::thumbs::thumbpages::find(dir.path(), key, 256, true)
                .isEmpty());
    const QString bmp =
        owl::media::thumbs::thumbpages::path(dir.path(), key, 256, false);
    const QString webp =
        owl::media::thumbs::thumbpages::path(dir.path(), key, 256, true);
    QVERIFY(
        owl::media::thumbs::thumbpages::write(bmp, QByteArrayLiteral("plain")));
    QCOMPARE(owl::media::thumbs::thumbpages::find(dir.path(), key, 256, true),
             bmp);
    QVERIFY(owl::media::thumbs::thumbpages::write(webp,
                                                  QByteArrayLiteral("small")));
    QCOMPARE(owl::media::thumbs::thumbpages::find(dir.path(), key, 256, true),
             webp);
    QCOMPARE(owl::media::thumbs::thumbpages::find(dir.path(), key, 256, false),
             bmp);
  }

  // ThumbService::redoAll() on its disk worker (the user, 2026-12-14:
  // "passa o redoThumbs ... pro Worker"): the pages and cut writes from
  // before the redo go; a page made after it, and any other file, stay.
  void onlyThePagesFromBeforeTheCutoffGo() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QDateTime cutoff = QDateTime::currentDateTimeUtc();
    const QDateTime before = cutoff.addSecs(-60);
    const QDateTime after = cutoff.addSecs(60);
    const auto make = [&dir](const QString& name, const QDateTime& when) {
      const QString path = dir.filePath(name);
      QFile file(path);
      QVERIFY(file.open(QIODevice::WriteOnly));
      file.write("x");
      file.flush();  // A write left in the buffer would set the time anew.
      QVERIFY(file.setFileTime(when, QFileDevice::FileModificationTime));
    };
    make(QStringLiteral("old.bmp"), before);
    make(QStringLiteral("old.webp"), before);
    make(QStringLiteral("cut.webp.part"), before);
    make(QStringLiteral("new.webp"), after);
    make(QStringLiteral("old.ktx2"), before);
    make(QStringLiteral("new.ktx2"), after);
    make(QStringLiteral("facts.json"), before);
    QCOMPARE(owl::media::thumbs::thumbpages::removeBefore(dir.path(), cutoff),
             4);
    QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("old.bmp"))));
    QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("old.webp"))));
    QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("cut.webp.part"))));
    QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("new.webp"))));
    QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("old.ktx2"))));
    QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("new.ktx2"))));
    QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("facts.json"))));
  }
  // The KTX2 pages (the ASTC thumbnails plan, 2026-12-18): one .ktx2 per
  // source, at the largest side asked so far, never above the picture's own.
  void pageSideMakesTheFirstPage() {
    namespace pages = owl::media::thumbs::thumbpages;
    QCOMPARE(pages::pageSide(300, 0, QSize(2000, 1000)), std::optional(320));
    QCOMPARE(pages::pageSide(1, 0, QSize(2000, 1000)), std::optional(64));
    QCOMPARE(pages::pageSide(5000, 0, QSize(8000, 6000)), std::optional(2048));
    // A size not known yet: the step still rounds, nothing caps it.
    QCOMPARE(pages::pageSide(300, 0, QSize()), std::optional(320));
  }

  void pageSideGrowsOnlyWhenTheSourceHasMore() {
    namespace pages = owl::media::thumbs::thumbpages;
    QCOMPARE(pages::pageSide(700, 320, QSize(2000, 1000)), std::optional(704));
    QCOMPARE(pages::pageSide(700, 320, QSize(400, 300)), std::optional(400));
    QCOMPARE(pages::pageSide(700, 400, QSize(400, 300)), std::nullopt);
  }

  void pageSideKeepsASmallerRequest() {
    namespace pages = owl::media::thumbs::thumbpages;
    QCOMPARE(pages::pageSide(128, 704, QSize(2000, 1000)), std::nullopt);
    QCOMPARE(pages::pageSide(704, 704, QSize(2000, 1000)), std::nullopt);
  }

  void ktx2PathAndFind() {
    namespace pages = owl::media::thumbs::thumbpages;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QCOMPARE(pages::path(QStringLiteral("/c"), QStringLiteral("abc")),
             QStringLiteral("/c/abc.ktx2"));
    QCOMPARE(pages::find(dir.path(), QStringLiteral("abc")), QString());
    QVERIFY(pages::write(pages::path(dir.path(), QStringLiteral("abc")),
                         QByteArray("ktx")));
    QCOMPARE(pages::find(dir.path(), QStringLiteral("abc")),
             dir.filePath(QStringLiteral("abc.ktx2")));
    // An old WebP of another key is no KTX2 page.
    QVERIFY(pages::write(dir.filePath(QStringLiteral("def-640.webp")),
                         QByteArray("webp")));
    QCOMPARE(pages::find(dir.path(), QStringLiteral("def")), QString());
  }

  void baseIsTheLongerSideInTheHeader() {
    namespace pages = owl::media::thumbs::thumbpages;
    owl::image::Pixels picture = owl::image::Pixels::make({300, 150});
    std::fill_n(picture.data.get(), picture.stride * 150, std::byte{0x80});
    const auto file = owl::texture::KtxImg::encode(picture);
    QVERIFY(file.has_value());
    const std::span<const std::byte> bytes = file->bytes();
    // QByteArray takes chars: the same size as std::byte
    const QByteArray page(std::bit_cast<const char*>(bytes.data()),
                          static_cast<qsizetype>(bytes.size()));
    QCOMPARE(pages::base(page), std::optional(300));
    QCOMPARE(pages::base(QByteArray("not a ktx2 page")), std::nullopt);
    QCOMPARE(pages::base(QByteArray()), std::nullopt);
  }

  void oldFoldersAreSwept() {
    namespace pages = owl::media::thumbs::thumbpages;
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString v4 = root.filePath(QStringLiteral("v4"));
    QVERIFY(QDir().mkpath(v4));
    for (const char* name : {"a-128.bmp", "a-640.webp", "b-256.webp.part"}) {
      QVERIFY(pages::write(v4 + QLatin1Char('/') + QLatin1String(name),
                           QByteArray("x")));
    }
    QCOMPARE(pages::removeOld(v4), 3);
    QVERIFY(!QFileInfo::exists(v4));    // the emptied folder goes too
    QCOMPARE(pages::removeOld(v4), 0);  // nothing there: nothing to do
    // A folder holding something else keeps it, and stays.
    const QString v3 = root.filePath(QStringLiteral("v3"));
    QVERIFY(QDir().mkpath(v3));
    QVERIFY(pages::write(v3 + QStringLiteral("/a-640.webp"), QByteArray("x")));
    QVERIFY(pages::write(v3 + QStringLiteral("/facts.json"), QByteArray("{}")));
    QCOMPARE(pages::removeOld(v3), 1);
    QVERIFY(QFileInfo::exists(v3 + QStringLiteral("/facts.json")));
  }
  // The KTX2 page store (ThumbService's disk side): written at the side
  // made, read at the side asked, remade only when the picture has more.
  static QImage gradient(int width, int height) {
    QImage image(width, height, QImage::Format_RGBA8888_Premultiplied);
    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) {
        image.setPixel(x, y,
                       qRgba(x * 255 / width, y * 255 / height, 128, 255));
      }
    }
    return image;
  }

  void keepThenLoadAtTheSideAsked() {
    namespace pages = owl::media::thumbs::thumbpages;
    using owl::texture::Gpu;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto kept =
        pages::keep(dir.path(), QStringLiteral("k"), gradient(320, 160));
    QVERIFY2(kept.has_value(), qPrintable(kept ? QString() : kept.error()));
    QVERIFY(*kept > 0);
    QCOMPARE(pages::base(read(pages::path(dir.path(), QStringLiteral("k")))),
             std::optional(320));
    // 300 px on a 2000-px picture: the 320 page covers it
    const auto loaded = pages::load(dir.path(), QStringLiteral("k"), 300,
                                    QSize(2000, 1000), Gpu::kRgba8);
    QVERIFY(loaded.has_value());
    QCOMPARE(loaded->width(), 320U);
    QCOMPARE(loaded->height(), 160U);
    QCOMPARE(loaded->levels().back().width, 1U);
    const QImage shown = pages::toImage(*loaded);
    QCOMPARE(shown.size(), QSize(320, 160));
    QVERIFY(qAbs(qRed(shown.pixel(300, 10)) - 300 * 255 / 320) < 24);
  }

  // On the calling thread (ThumbCache's, and the small pages of "Compress
  // thumbnails"): the same page to the readers, in its own blocks to a GPU.
  void keptByThisCore_data() {
    using owl::media::thumbs::thumbpages::Encoder;
    using owl::texture::Gpu;
    QTest::addColumn<Encoder>("encoder");
    QTest::addColumn<Gpu>("format");
    QTest::newRow("4x4") << Encoder::kThisCore << Gpu::kAstc4x4;
    QTest::newRow("small") << Encoder::kSmall << Gpu::kAstc6x6;
  }
  void keptByThisCore() {
    QFETCH(owl::media::thumbs::thumbpages::Encoder, encoder);
    QFETCH(owl::texture::Gpu, format);
    namespace pages = owl::media::thumbs::thumbpages;
    using owl::texture::Gpu;
    QTemporaryDir dir;
    const auto kept = pages::keep(dir.path(), QStringLiteral("k"),
                                  gradient(320, 160), encoder);
    QVERIFY2(kept.has_value(), qPrintable(kept ? QString() : kept.error()));
    const auto loaded = pages::load(dir.path(), QStringLiteral("k"), 300,
                                    QSize(2000, 1000), Gpu::kRgba8);
    QVERIFY(loaded.has_value());
    const QImage shown = pages::toImage(*loaded);
    QCOMPARE(shown.size(), QSize(320, 160));
    QVERIFY(qAbs(qRed(shown.pixel(300, 10)) - 300 * 255 / 320) < 24);
    // For the GPU, as it is on the disk.
    const auto astc = pages::load(dir.path(), QStringLiteral("k"), 300,
                                  QSize(2000, 1000), Gpu::kAstc4x4);
    QVERIFY(astc.has_value());
    QCOMPARE(astc->format(), format);
  }

  void loadAskingMoreIsTooSmall() {
    namespace pages = owl::media::thumbs::thumbpages;
    using owl::texture::Gpu;
    QTemporaryDir dir;
    QVERIFY(pages::keep(dir.path(), QStringLiteral("k"), gradient(320, 160))
                .has_value());
    const auto loaded = pages::load(dir.path(), QStringLiteral("k"), 700,
                                    QSize(2000, 1000), Gpu::kRgba8);
    QVERIFY(!loaded.has_value());
    QCOMPARE(loaded.error(), pages::Miss::kTooSmall);
    QVERIFY(QFileInfo::exists(
        pages::path(dir.path(), QStringLiteral("k"))));  // kept until remade
  }

  void loadAskingLessReadsTheSameFile() {
    namespace pages = owl::media::thumbs::thumbpages;
    using owl::texture::Gpu;
    QTemporaryDir dir;
    QVERIFY(pages::keep(dir.path(), QStringLiteral("k"), gradient(704, 352))
                .has_value());
    const auto loaded = pages::load(dir.path(), QStringLiteral("k"), 128,
                                    QSize(2000, 1000), Gpu::kRgba8);
    QVERIFY(loaded.has_value());
    QCOMPARE(loaded->width(),
             176U);  // the smallest level covering 128: 704 / 4
  }

  void aSmallPictureStaysAtItsSize() {
    namespace pages = owl::media::thumbs::thumbpages;
    using owl::texture::Gpu;
    QTemporaryDir dir;
    QVERIFY(pages::keep(dir.path(), QStringLiteral("k"), gradient(200, 150))
                .has_value());
    const auto loaded = pages::load(dir.path(), QStringLiteral("k"), 640,
                                    QSize(200, 150), Gpu::kRgba8);
    QVERIFY(loaded.has_value());
    QCOMPARE(loaded->width(), 200U);
  }

  void loadGivesAstcWhenAsked() {
    namespace pages = owl::media::thumbs::thumbpages;
    using owl::texture::Gpu;
    QTemporaryDir dir;
    QVERIFY(pages::keep(dir.path(), QStringLiteral("k"), gradient(128, 64))
                .has_value());
    const auto loaded = pages::load(dir.path(), QStringLiteral("k"), 128,
                                    QSize(), Gpu::kAstc4x4);
    QVERIFY(loaded.has_value());
    QCOMPARE(loaded->format(), Gpu::kAstc4x4);
    QVERIFY(
        pages::toImage(*loaded).isNull());  // ASTC has no pixels for the CPU
  }

  void aMissingPageIsNone() {
    namespace pages = owl::media::thumbs::thumbpages;
    QTemporaryDir dir;
    const auto loaded = pages::load(dir.path(), QStringLiteral("k"), 128,
                                    QSize(), owl::texture::Gpu::kRgba8);
    QVERIFY(!loaded.has_value());
    QCOMPARE(loaded.error(), pages::Miss::kNone);
  }

  void aBrokenPageIsRemoved() {
    namespace pages = owl::media::thumbs::thumbpages;
    QTemporaryDir dir;
    const QString page = pages::path(dir.path(), QStringLiteral("k"));
    QVERIFY(pages::write(page, QByteArray("cut short: no KTX2 here")));
    const auto loaded = pages::load(dir.path(), QStringLiteral("k"), 128,
                                    QSize(), owl::texture::Gpu::kRgba8);
    QVERIFY(!loaded.has_value());
    QCOMPARE(loaded.error(), pages::Miss::kBroken);
    QVERIFY(!QFileInfo::exists(page));
  }

  void keepRefusesNoPicture() {
    namespace pages = owl::media::thumbs::thumbpages;
    QTemporaryDir dir;
    QVERIFY(
        !pages::keep(dir.path(), QStringLiteral("k"), QImage()).has_value());
    QVERIFY(!QFileInfo::exists(pages::path(dir.path(), QStringLiteral("k"))));
  }

  // Out of the cache, pages and all, once; never over a folder in use (the
  // user, 2026-12-24: "para não estourar o cache").
  void theFolderMovesWhole() {
    QTemporaryDir root;
    const QString from = root.filePath(QStringLiteral("cache/thumbs/v5"));
    const QString to = root.filePath(QStringLiteral("kept/thumbs/v5"));
    QVERIFY(!owl::media::thumbs::thumbpages::moveFolder(from, to));
    QVERIFY(QDir().mkpath(from));
    QFile page(from + QStringLiteral("/a.ktx2"));
    QVERIFY(page.open(QIODevice::WriteOnly));
    page.write("page");
    page.close();
    QVERIFY(owl::media::thumbs::thumbpages::moveFolder(from, to));
    QVERIFY(!QFile::exists(from));
    QCOMPARE(QFileInfo(to + QStringLiteral("/a.ktx2")).size(), 4);
    QVERIFY(QDir().mkpath(from));
    QVERIFY(!owl::media::thumbs::thumbpages::moveFolder(from, to));
    QVERIFY(QFile::exists(to + QStringLiteral("/a.ktx2")));
  }
};

QTEST_GUILESS_MAIN(TestThumbPages)
#include "tst_thumbpages.moc"
