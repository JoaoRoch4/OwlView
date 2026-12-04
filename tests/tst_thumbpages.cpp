// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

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
};

QTEST_GUILESS_MAIN(TestThumbPages)
#include "tst_thumbpages.moc"
