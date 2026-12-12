// SPDX-License-Identifier: BSD-3-Clause

// owl::fileinfo's presence rules (owl-stl's stl/fileinfo/present.h): a
// field only shows when the file really has it, so every sentinel a
// library uses for "unknown" turns into std::nullopt, while a real zero
// (0 EV of exposure bias) stays a value.

#include <owl/fileinfo/present.h>

#include <QTest>
#include <cstdint>
#include <limits>
#include <string>

using owl::fileinfo::Fraction;
using owl::fileinfo::isUnknownWord;
using owl::fileinfo::presentFraction;
using owl::fileinfo::presentPositive;
using owl::fileinfo::presentText;

class TestFileInfoPresent : public QObject {
  Q_OBJECT

 private slots:
  // Text is trimmed of spaces, tabs, line breaks and the NULs EXIF pads
  // its fields with.
  void textIsTrimmed() {
    QCOMPARE(presentText("  Canon  ").value_or(""), std::string("Canon"));
    QCOMPARE(presentText(std::string("Nikon\0\0\0", 8)).value_or(""),
             std::string("Nikon"));
    QCOMPARE(presentText("\tline\n").value_or(""), std::string("line"));
  }

  // Nothing left after the trim is no text at all.
  void emptyTextIsAbsent() {
    QVERIFY(!presentText("").has_value());
    QVERIFY(!presentText("   ").has_value());
    QVERIFY(!presentText(std::string("\0\0", 2)).has_value());
  }

  // The words libraries write for "unknown", in any case.
  void unknownWordsAreAbsent_data() {
    QTest::addColumn<QString>("text");
    QTest::newRow("unknown") << "unknown";
    QTest::newRow("Unknown") << "Unknown";
    QTest::newRow("UNSPECIFIED") << "UNSPECIFIED";
    QTest::newRow("undefined") << "undefined";
    QTest::newRow("none") << "none";
    QTest::newRow("language und") << "und";
    QTest::newRow("n/a") << "N/A";
    QTest::newRow("exiv2 dashes") << "----";
    QTest::newRow("exiv2 (0)") << "(0)";
    QTest::newRow("padded") << "  unknown  ";
  }
  void unknownWordsAreAbsent() {
    QFETCH(QString, text);
    QVERIFY(isUnknownWord(text.trimmed().toStdString()));
    QVERIFY(!presentText(text.toStdString()).has_value());
  }

  // A word that only contains one of them is real text.
  void realTextStays() {
    QCOMPARE(presentText("Unknown Pleasures").value_or(""),
             std::string("Unknown Pleasures"));
    QCOMPARE(presentText("none of the above").value_or(""),
             std::string("none of the above"));
    QCOMPARE(presentText("0").value_or(""), std::string("0"));
  }

  // Counts, sizes and rates are only real above zero (bit_rate,
  // sample_rate, nb_frames, codec_tag...).
  void positiveOnly() {
    QCOMPARE(presentPositive(std::int64_t{128000}).value_or(0),
             std::int64_t{128000});
    QVERIFY(!presentPositive(std::int64_t{0}).has_value());
    QVERIFY(!presentPositive(-1).has_value());
    QVERIFY(!presentPositive(0.0).has_value());
    QCOMPARE(presentPositive(23.976).value_or(0.0), 23.976);
  }

  // A fraction (an aspect ratio, a frame rate) needs both parts above
  // zero: FFmpeg's "unknown" is 0/1 or 0/0.
  void fractions() {
    const auto rate = presentFraction(24000, 1001);
    QVERIFY(rate.has_value());
    QCOMPARE(rate->num, std::int64_t{24000});
    QCOMPARE(rate->den, std::int64_t{1001});
    QCOMPARE(rate->value(), 24000.0 / 1001.0);
    QVERIFY(!presentFraction(0, 1).has_value());
    QVERIFY(!presentFraction(0, 0).has_value());
    QVERIFY(!presentFraction(1, 0).has_value());
    QVERIFY(!presentFraction(-1, 1).has_value());
    QCOMPARE((Fraction{.num = 16, .den = 9}), (Fraction{.num = 16, .den = 9}));
  }

  // The checks are constexpr: a table of rules can be checked at compile
  // time too.
  void compileTime() {
    static_assert(presentPositive(1).has_value());
    static_assert(!presentPositive(0).has_value());
    static_assert(presentFraction(16, 9).has_value());
    static_assert(!presentFraction(0, 1).has_value());
    QVERIFY(presentPositive(std::numeric_limits<std::int64_t>::max()));
  }
};

QTEST_MAIN(TestFileInfoPresent)
#include "tst_fileinfopresent.moc"
