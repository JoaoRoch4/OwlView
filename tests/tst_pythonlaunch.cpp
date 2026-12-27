// SPDX-License-Identifier: BSD-3-Clause
// The commands the app opens its two Pythons with (pythonlaunch.h), built in
// C++ for owl::async::process: yt-dlp exactly as youtubedl-android 0.18.1
// opened it (YoutubeDL.executeImpl and YoutubeDLRequest.buildCommand), and
// gallery-dl as GalleryDl.kt did (the user, 2026-12-27: "a e b em
// owl::async::process").
#include <owl/async/process.h>

#include <QObject>
#include <QStringList>
#include <QTest>
#include <QUrl>
#include <algorithm>
#include <string>
#include <vector>

#include "connection/python/pythonlaunch.h"

namespace {

using owl::connection::python::PythonPaths;

const PythonPaths kPaths{.nativeLibraryDir = "/lib",
                         .noBackupFilesDir = "/nb",
                         .cacheDir = "/cache"};

/** Whether env has exactly that entry. */
bool has(const std::vector<std::string>& env, const std::string& entry) {
  return std::ranges::count(env, entry) == 1;
}

}  // namespace

class TestPythonLaunch : public QObject {
  Q_OBJECT

 private slots:
  void ytDlpSpecAndroid() {
    const owl::async::process_spec spec = owl::connection::python::ytDlpSpec(
        kPaths, {"-f", "best"}, QUrl("https://x.test/v?a=b c"), "7");
    QCOMPARE(spec.id, std::string("7"));
    QCOMPARE(spec.name, std::string("yt-dlp"));
    QCOMPARE(spec.program, std::string("/lib/libpython.so"));
    // The library's options first, then the app's, then the link: yt-dlp
    // keeps the last of each option, so the app's win, as before.
    QCOMPARE(
        spec.args,
        (std::vector<std::string>{
            "/nb/youtubedl-android/yt-dlp/yt-dlp", "--no-cache-dir",
            "--js-runtimes", "quickjs:/lib/libqjs.so", "--ffmpeg-location",
            "/lib/libffmpeg.so", "-f", "best", "https://x.test/v?a=b%20c"}));
    const std::string packages = "/nb/youtubedl-android/packages";
    QVERIFY(has(spec.env,
                "LD_LIBRARY_PATH=" + packages + "/python/usr/lib:" + packages +
                    "/ffmpeg/usr/lib:" + packages + "/aria2c/usr/lib"));
    QVERIFY(has(spec.env,
                "SSL_CERT_FILE=" + packages + "/python/usr/etc/tls/cert.pem"));
    QVERIFY(has(spec.env, "PATH=" + qgetenv("PATH").toStdString() + ":/lib"));
    QVERIFY(has(spec.env, "PYTHONHOME=" + packages + "/python/usr"));
    QVERIFY(has(spec.env, "HOME=" + packages + "/python/usr"));
    QVERIFY(has(spec.env, "TMPDIR=/cache"));
    QCOMPARE(spec.env.size(), std::size_t{6});
    // Over the app's environment (ANDROID_ROOT and the rest), not in its
    // place.
    QVERIFY(!spec.clear_env);
    QVERIFY(!spec.merge_err);
  }

  void galleryDlSpecAndroid() {
    const owl::async::process_spec spec =
        owl::connection::python::galleryDlSpec(
            kPaths, "/nb/g.zip", {"--simulate", "https://x.test/p/1"}, "8");
    QCOMPARE(spec.id, std::string("8"));
    QCOMPARE(spec.name, std::string("gallery-dl"));
    QCOMPARE(spec.program, std::string("/lib/libpython.so"));
    QCOMPARE(spec.args,
             (std::vector<std::string>{"-m", "gallery_dl", "--simulate",
                                       "https://x.test/p/1"}));
    const std::string home = "/nb/youtubedl-android/packages/python/usr";
    QVERIFY(has(spec.env, "LD_LIBRARY_PATH=" + home + "/lib"));
    QVERIFY(has(spec.env, "SSL_CERT_FILE=" + home + "/etc/tls/cert.pem"));
    QVERIFY(has(spec.env, "PYTHONHOME=" + home));
    QVERIFY(has(spec.env, "HOME=" + home));
    QVERIFY(has(spec.env, "TMPDIR=/cache"));
    QVERIFY(has(spec.env, "PYTHONPATH=/nb/g.zip"));
    QCOMPARE(spec.env.size(), std::size_t{6});
    QVERIFY(!spec.clear_env);
    // stderr with stdout, as GalleryDl.kt's redirectErrorStream(true).
    QVERIFY(spec.merge_err);
  }
};

QTEST_GUILESS_MAIN(TestPythonLaunch)
#include "tst_pythonlaunch.moc"
