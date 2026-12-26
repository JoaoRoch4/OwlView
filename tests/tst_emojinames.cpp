// SPDX-License-Identifier: BSD-3-Clause

#include <QList>
#include <QRawFont>
#include <QSet>
#include <QString>
#include <QTest>
#include <QUrl>

#include "emojinames.h"

using owl::presentation::ui::emojiName;
using owl::presentation::ui::EmojiNames;

// The emoji a file's name shows as while names are hidden (`blur on`; the
// user, 2026-12-26: "borra os nomes dos arquivos também subistitui por
// emojis").
class TestEmojiNames : public QObject {
  Q_OBJECT

 private slots:
  // As much of a line as the name, and only its extension left to read.
  void asLongAsTheNameWithItsExtension() {
    // 25 letters: ten emoji.
    const QString shown =
        emojiName(QStringLiteral("holiday at the beach 2026.mp4"));
    QVERIFY2(shown.endsWith(QStringLiteral(".mp4")), qPrintable(shown));
    const QList<uint> points = shown.chopped(4).toUcs4();
    QCOMPARE(points.size(), 10);
    for (const uint point : points) QVERIFY(point > 0x2000);
    // A longer name, more of them; the shortest, two.
    QCOMPARE(emojiName(QString(50, u'a')).toUcs4().size(), 20);
    QCOMPARE(emojiName(QStringLiteral("1.png")).chopped(4).toUcs4().size(), 2);
  }

  // After another dot there may be a word of the title.
  void onlyAMediaExtensionShows() {
    for (const QString& name :
         {QStringLiteral("Mr. Robot"), QStringLiteral("a trip.to rome"),
          QStringLiteral("notes.secret"), QStringLiteral("no dot at all")}) {
      for (const uint point : emojiName(name).toUcs4())
        QVERIFY2(point > 0x2000, qPrintable(name));
    }
    QVERIFY(emojiName(QStringLiteral("SONG.FLAC"))
                .endsWith(QStringLiteral(".FLAC")));
  }

  // Written down, not only asked twice: the same in the next run of the app.
  void theSameNameIsAlwaysTheSameEmoji() {
    QCOMPARE(emojiName(QStringLiteral("clip one.mp4")),
             QStringLiteral("🎈🐳🐸.mp4"));
    QCOMPARE(EmojiNames::of(QStringLiteral("clip one.mp4")),
             emojiName(QStringLiteral("clip one.mp4")));
  }

  // The app's font draws each of them (emoji/make_emoji.py run again after a
  // change of the list): the system's bitmaps never stand in.
  void theFontHasThemAll() {
    const QRawFont font(
        QStringLiteral(TESTS_DATA_DIR
                       "/../../src/presentation/ui/emoji/owl-emoji.ttf"),
        16);
    QVERIFY(font.isValid());
    QSet<uint> seen;
    for (int n = 0; n < 400; ++n) {
      for (const uint point : emojiName(QString::number(n)).toUcs4()) {
        seen.insert(point);
        QVERIFY2(font.supportsCharacter(point),
                 qPrintable(QString::number(point, 16)));
      }
    }
    QCOMPARE(seen.size(), 64);  // Every one came up.
  }

  // A numbered series, as a camera names its files: told apart.
  void namesAlikeLookDifferent() {
    QSet<QString> seen;
    for (int n = 0; n < 500; ++n) {
      seen.insert(emojiName(QStringLiteral("VID_20261226_%1.mp4").arg(n)));
      seen.insert(emojiName(QStringLiteral("holiday clip %1").arg(n)));
    }
    QCOMPARE(seen.size(), 1000);
  }

  void noNameStaysNone() {
    QVERIFY(emojiName(QString()).isEmpty());
    const QString path = QStringLiteral("/m/a.mp4");
    QCOMPARE(EmojiNames::inPath(path, QUrl()), path);
  }

  void aPathKeepsItsFolders() {
    const QUrl source =
        QUrl::fromLocalFile(QStringLiteral("/sdcard/Movies/férias 1.mp4"));
    QCOMPARE(EmojiNames::inPath(QStringLiteral("/sdcard/Movies/férias 1.mp4"),
                                source),
             QStringLiteral("/sdcard/Movies/") +
                 emojiName(QStringLiteral("férias 1.mp4")));
    QCOMPARE(EmojiNames::inPath(QStringLiteral("12 MB"), source),
             QStringLiteral("12 MB"));
  }
};

QTEST_MAIN(TestEmojiNames)
#include "tst_emojinames.moc"
