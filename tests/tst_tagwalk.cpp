// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <atomic>

#include "tagwalk.h"

namespace {

/** Makes the file at path under root, its folders too. */
void touch(const QTemporaryDir& root, const QString& path) {
  const QString full = root.filePath(path);
  QDir().mkpath(QFileInfo(full).absolutePath());
  QFile file(full);
  QVERIFY(file.open(QIODevice::WriteOnly));
}

/** mediaUnder(root), relative to root. */
QStringList walk(const QTemporaryDir& root, bool stop = false) {
  const std::atomic_bool stopped{stop};
  QStringList found;
  const QDir dir(root.path());
  for (const QString& path :
       owl::jobs::tagwalk::mediaUnder(root.path(), stopped)) {
    found.append(dir.relativeFilePath(path));
  }
  return found;
}

}  // namespace

class TestTagWalk : public QObject {
  Q_OBJECT

 private slots:
  // No depth limit, unlike the index's walk (3 levels).
  void findsEveryDepth() {
    const QTemporaryDir root;
    touch(root, QStringLiteral("a.mp4"));
    touch(root, QStringLiteral("1/2/3/4/5/b.jpg"));
    QCOMPARE(walk(root),
             QStringList({QStringLiteral("1/2/3/4/5/b.jpg"),
                          QStringLiteral("a.mp4")}));
  }

  // Hidden folders, and Android/ right under the root (apps' own data),
  // are left out; an Android folder deeper down is an ordinary folder.
  void skipsHiddenAndAndroid() {
    const QTemporaryDir root;
    touch(root, QStringLiteral(".thumbs/c.mp4"));
    touch(root, QStringLiteral("Android/media/d.mp4"));
    touch(root, QStringLiteral("x/Android/e.mp4"));
    QCOMPARE(walk(root), QStringList({QStringLiteral("x/Android/e.mp4")}));
  }

  // A link back up would walk forever; links are never followed.
  void doesNotFollowLinks() {
    const QTemporaryDir root;
    touch(root, QStringLiteral("sub/f.mkv"));
    QVERIFY(QFile::link(root.path(), root.filePath(QStringLiteral("sub/up"))));
    QCOMPARE(walk(root), QStringList({QStringLiteral("sub/f.mkv")}));
  }

  void onlyMedia() {
    const QTemporaryDir root;
    touch(root, QStringLiteral("g.txt"));
    touch(root, QStringLiteral("h.webm"));
    QCOMPARE(walk(root), QStringList({QStringLiteral("h.webm")}));
  }

  void stopsAtOnce() {
    const QTemporaryDir root;
    touch(root, QStringLiteral("i.mp4"));
    QVERIFY(walk(root, true).isEmpty());
  }
};

QTEST_GUILESS_MAIN(TestTagWalk)
#include "tst_tagwalk.moc"
