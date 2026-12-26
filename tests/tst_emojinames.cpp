// SPDX-License-Identifier: BSD-3-Clause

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
  void fourEmojiAndNoLetterOfTheName() {
    const QString shown = emojiName(QStringLiteral("holiday 2026.mp4"));
    QCOMPARE(shown.toUcs4().size(), 4);
    for (const char32_t point : shown.toUcs4()) QVERIFY(point > 0x2000);
  }

  // Written down, not only asked twice: the same in the next run of the app.
  void theSameNameIsAlwaysTheSameEmoji() {
    QCOMPARE(emojiName(QStringLiteral("clip.mp4")), QStringLiteral("💎🍔🌴🍇"));
    QCOMPARE(EmojiNames::of(QStringLiteral("clip.mp4")),
             emojiName(QStringLiteral("clip.mp4")));
  }

  // A numbered series, as a camera names its files: told apart.
  void namesAlikeLookDifferent() {
    QSet<QString> seen;
    for (int n = 0; n < 500; ++n) {
      seen.insert(emojiName(QStringLiteral("VID_%1.mp4").arg(n)));
      seen.insert(emojiName(QStringLiteral("clip %1").arg(n)));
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
