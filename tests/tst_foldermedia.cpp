// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "foldermedia.h"

namespace {

void touch(const QString& path) {
  QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
}

QStringList namesOf(const QList<QUrl>& sources) {
  QStringList names;
  for (const QUrl& source : sources) names.append(source.fileName());
  return names;
}

}  // namespace

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestFolderMedia : public QObject {
  Q_OBJECT

 private slots:
  // "Add folder": the media straight in the folder, as episodes go.
  void onlyMediaInNaturalOrder() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    for (const char* name : {"ep10.mp4", "ep2.mp4", "Ep1.MKV", "notes.txt",
                             ".hidden.mp4", "cover.png", "song.mp3"}) {
      touch(dir.filePath(QString::fromLatin1(name)));
    }
    touch(dir.filePath(QStringLiteral("sub/deeper.mp4")));
    const QList<QUrl> sources =
        owl::storage::mediaInFolder(QUrl::fromLocalFile(dir.path()));
    QCOMPARE(
        namesOf(sources),
        QStringList({QStringLiteral("cover.png"), QStringLiteral("Ep1.MKV"),
                     QStringLiteral("ep2.mp4"), QStringLiteral("ep10.mp4"),
                     QStringLiteral("song.mp3")}));
    QVERIFY(sources.first().isLocalFile());
  }

  void emptyOrMissingFolderIsEmpty() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(
        owl::storage::mediaInFolder(QUrl::fromLocalFile(dir.path())).isEmpty());
    QVERIFY(owl::storage::mediaInFolder(
                QUrl::fromLocalFile(dir.filePath("missing")))
                .isEmpty());
  }
};

QTEST_MAIN(TestFolderMedia)
#include "tst_foldermedia.moc"
