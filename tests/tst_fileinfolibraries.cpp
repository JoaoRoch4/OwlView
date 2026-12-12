// SPDX-License-Identifier: BSD-3-Clause

// owl::fileinfo::enabledLibraries() (owl-stl's stl/fileinfo/libraries.h):
// the OwlView reads every file with FFmpeg, TagLib and Exiv2, all three on
// (the user, 2026-12-08). cmake/owl.cmake stops the configure when one is
// off; this checks it again in the C++, on the macros the test sees and on
// the library as it was compiled.

#include <owl/fileinfo/libraries.h>

#include <QTest>

static_assert(OWL_FFMPEG && OWL_TAGLIB && OWL_EXIV2,
              "the OwlView reads every file with FFmpeg, TagLib and Exiv2: "
              "configure with OWL_FFMPEG, OWL_TAGLIB and OWL_EXIV2 "
              "ON (cmake/owl.cmake)");

class TestFileInfoLibraries : public QObject {
  Q_OBJECT

 private slots:
  // What the library says it was compiled with: all three.
  void allThreeOn() {
    const owl::fileinfo::Libraries on = owl::fileinfo::enabledLibraries();
    QVERIFY(on.ffmpeg);
    QVERIFY(on.taglib);
    QVERIFY(on.exiv2);
    QVERIFY(on.all());
  }

  // HEIC, AVIF and CR3 are BMFF files: Exiv2 reads their camera, GPS and
  // tags only built with them (the user, 2026-12-08: "adiciona o port",
  // vcpkg's exiv2 feature bmff in vcpkg.json and tests/vcpkg.json).
  void exiv2ReadsHeif() { QVERIFY(owl::fileinfo::enabledLibraries().heif); }

  // all() needs every one: a single library off is not "all".
  void allNeedsEveryOne() {
    QVERIFY(!(owl::fileinfo::Libraries{
                  .ffmpeg = false, .taglib = true, .exiv2 = true})
                 .all());
    QVERIFY(!(owl::fileinfo::Libraries{
                  .ffmpeg = true, .taglib = false, .exiv2 = true})
                 .all());
    QVERIFY(!(owl::fileinfo::Libraries{
                  .ffmpeg = true, .taglib = true, .exiv2 = false})
                 .all());
  }
};

QTEST_MAIN(TestFileInfoLibraries)
#include "tst_fileinfolibraries.moc"
