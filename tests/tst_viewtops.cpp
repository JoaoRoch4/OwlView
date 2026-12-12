// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

#include "viewtops.h"

namespace {

QString pathOf(const QString& name) {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         "/" + name;
}

}  // namespace

class TestViewTops : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  // Kept for each folder (a trailing slash the same), and on the disk for
  // the next run.
  void keptPerFolderAndSaved() {
    const QString name = QStringLiteral("tops-saved.json");
    QFile::remove(pathOf(QStringLiteral("tops-saved.bin")));
    const QUrl movies = QUrl::fromLocalFile("/s/Movies");
    const QUrl music = QUrl::fromLocalFile("/s/Music");
    {
      owl::storage::ViewTops tops(name);
      QVERIFY(tops.top(movies).isEmpty());
      tops.keep(movies, QUrl::fromLocalFile("/s/Movies/b.mp4"));
      tops.keep(music, QUrl::fromLocalFile("/s/Music/x.mp3"));
      QCOMPARE(tops.top(QUrl::fromLocalFile("/s/Movies/")),
               QUrl::fromLocalFile("/s/Movies/b.mp4"));
      tops.keep(music, QUrl());
      QVERIFY(tops.top(music).isEmpty());
    }  // Written as it goes (StateFile flushes at the end).
    owl::storage::ViewTops again(name);
    QCOMPARE(again.top(movies), QUrl::fromLocalFile("/s/Movies/b.mp4"));
    QVERIFY(again.top(music).isEmpty());
  }

  // Past kMaxFolders the folder scrolled longest ago goes.
  void oldestFolderGoes() {
    const QString name = QStringLiteral("tops-cap.json");
    QFile::remove(pathOf(QStringLiteral("tops-cap.bin")));
    owl::storage::ViewTops tops(name);
    qint64 now = 1000;
    tops.setClock([&now] { return now; });
    for (int n = 0; n <= owl::storage::ViewTops::kMaxFolders; ++n) {
      ++now;
      tops.keep(QUrl::fromLocalFile(QString("/s/%1").arg(n)),
                QUrl::fromLocalFile(QString("/s/%1/a.mp4").arg(n)));
    }
    QVERIFY(tops.top(QUrl::fromLocalFile("/s/0")).isEmpty());
    QVERIFY(!tops.top(QUrl::fromLocalFile("/s/1")).isEmpty());
    QVERIFY(!tops.top(QUrl::fromLocalFile(QString("/s/%1").arg(
                          owl::storage::ViewTops::kMaxFolders)))
                 .isEmpty());
  }

  // A file that can't be read is set aside, not taken as empty and lost.
  void unreadableFileIsSetAside() {
    const QString name = QStringLiteral("tops-bad.json");
    const QString bin = pathOf(QStringLiteral("tops-bad.bin"));
    QFile::remove(bin + ".bad");
    {
      QFile file(bin);
      QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
      file.write("not msgpack");
    }
    owl::storage::ViewTops tops(name);
    QVERIFY(QFile::exists(bin + ".bad"));
  }
};

QTEST_MAIN(TestViewTops)
#include "tst_viewtops.moc"
