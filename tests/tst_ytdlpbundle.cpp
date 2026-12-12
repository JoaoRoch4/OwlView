// SPDX-License-Identifier: BSD-3-Clause

#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include "ytdlp.h"

using owl::connection::web::ytdlp::dropStaleBundle;

/**
 * The yt-dlp in the APK (res/raw/ytdlp, GitHub's, built with the APK since
 * 0.0.79) against the one youtubedl-android unpacked for an older build: the
 * library copies its raw resource only when the file is missing, so a new
 * build drops the old copy once, and the library unpacks the APK's again.
 */
class TestYtdlpBundle : public QObject {
  Q_OBJECT

 private slots:
  // The phone's case: the app before 0.0.79 unpacked 2025.11.12 and never
  // kept a build, so the first run of this one drops it.
  void anAppThatNeverKeptABuildDropsTheCopy() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath("settings.ini"), QSettings::IniFormat);
    const QString unpacked = dir.filePath("yt-dlp");
    write(unpacked);

    QVERIFY(dropStaleBundle(unpacked, "0.0.79", settings));
    QVERIFY(!QFile::exists(unpacked));
  }

  void aNewBuildDropsTheCopyOnce() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath("settings.ini"), QSettings::IniFormat);
    const QString unpacked = dir.filePath("yt-dlp");
    QVERIFY(!dropStaleBundle(unpacked, "0.0.79", settings));  // Nothing yet.
    write(unpacked);  // What the library unpacked for 0.0.79.

    QVERIFY(dropStaleBundle(unpacked, "0.0.80", settings));
    QVERIFY(!QFile::exists(unpacked));
    write(unpacked);  // The library unpacks 0.0.80's.
    QVERIFY(!dropStaleBundle(unpacked, "0.0.80", settings));
    QVERIFY(QFile::exists(unpacked));
  }

  void theSameBuildKeepsTheCopy() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("settings.ini");
    const QString unpacked = dir.filePath("yt-dlp");
    {
      QSettings settings(path, QSettings::IniFormat);
      QVERIFY(!dropStaleBundle(unpacked, "0.0.79", settings));
    }
    write(unpacked);
    // A later run, its own settings object: the build was kept on disk.
    QSettings settings(path, QSettings::IniFormat);
    QVERIFY(!dropStaleBundle(unpacked, "0.0.79", settings));
    QVERIFY(QFile::exists(unpacked));
  }

 private:
  static void write(const QString& path) {
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("#!/usr/bin/env python3\n");
  }
};

QTEST_MAIN(TestYtdlpBundle)
#include "tst_ytdlpbundle.moc"
