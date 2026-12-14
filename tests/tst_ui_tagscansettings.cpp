// SPDX-License-Identifier: BSD-3-Clause

#include <atomic>
#include <chrono>

#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include "boardlogins.h"
#include "mediadb.h"
#include "posttags.h"
#include "preferences.h"
#include "tagscan.h"
#include "uiharness.h"

namespace {

/** readFileTags() for the tests: character:y inside a.mp4, else none. */
QList<owl::library::post::PostTag> fakeReader(const QString& path) {
  if (QFileInfo(path).fileName() == QLatin1String("a.mp4")) {
    return {{QStringLiteral("character"), QStringLiteral("y")}};
  }
  return {};
}

/** Set by heldReader() once it holds a file; the test lets it go. */
std::atomic_bool g_holding{false};
std::atomic_bool g_release{false};

/**
 * fakeReader() that holds its file until the test lets it go (at most 10 s):
 * the scan is still going at the test's second tap, however fast the walk.
 */
QList<owl::library::post::PostTag> heldReader(const QString& path) {
  g_holding = true;
  const QDeadlineTimer deadline(std::chrono::seconds(10));
  while (!g_release && !deadline.hasExpired()) {
    QThread::sleep(std::chrono::milliseconds(10));
  }
  return fakeReader(path);
}

void touch(const QString& path) {
  QDir().mkpath(QFileInfo(path).absolutePath());
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
}

// Settings → Files' tags section on the real TagScan, over a folder of two
// files in a temporary folder, without rule34's key.
struct Scene {
  QTemporaryDir dir;
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  owl::library::database::MediaDb db{
      dir.filePath(QStringLiteral("media.db"))};
  owl::connection::gallery::BoardLogins logins;
  owl::jobs::TagScan scan{nullptr};
  QString tree = dir.filePath(QStringLiteral("tree"));
  UiHarness ui;  // Last: its items go first.

  Scene() {
    scan.setTagReader(&fakeReader);
    touch(tree + QStringLiteral("/deep/1/2/3/4/a.mp4"));
    touch(tree + QStringLiteral("/b.jpg"));
    scan.setFolder(tree);
  }

  bool open() {
    return ui.load(QStringLiteral("MediaPlayer"),
                   QStringLiteral("TagScanSettings"), {}) != nullptr;
  }

  QQuickItem* find(const char* name) const {
    return ui.find(QString::fromLatin1(name));
  }
  QString textOf(const char* name) const {
    QQuickItem* item = find(name);
    return item ? item->property("text").toString() : QString();
  }
  bool backupKept() const {
    return QFile::exists(dir.filePath(QStringLiteral("media.db.bak")));
  }
};

}  // namespace

// The tags of a folder every level down and Redo all (TagScanSettings.qml),
// as the finger uses them.
class TestUiTagScanSettings : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // The row says the folder chosen; with none, the whole storage.
  void theRowNamesTheFolder() {
    Scene scene;
    QVERIFY(scene.open());
    QCOMPARE(scene.textOf("tagFolderRow"), QStringLiteral("tree"));
    scene.scan.setFolder({});
    QTRY_COMPARE(scene.textOf("tagFolderRow"), QStringLiteral("Whole storage"));
  }

  // A tap starts the scan and the button says Stop; another stops it
  // before the second file.
  void buttonStartsAndStops() {
    Scene scene;
    g_holding = false;
    g_release = false;
    scene.scan.setTagReader(&heldReader);
    QVERIFY(scene.open());
    QQuickItem* button = scene.find("deepScanButton");
    QVERIFY(button);
    QCOMPARE(scene.textOf("deepScanButton"), QStringLiteral("Fetch tags"));
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.ui.tap(button);
    QTRY_VERIFY(g_holding.load());  // On the first file, b.jpg.
    QCOMPARE(scene.textOf("deepScanButton"), QStringLiteral("Stop"));
    scene.ui.tap(button);
    g_release = true;
    QTRY_COMPARE(ended.count(), 1);
    QTRY_COMPARE(scene.textOf("deepScanButton"), QStringLiteral("Fetch tags"));
    // Stopped after b.jpg: a.mp4 was never checked.
    QTRY_COMPARE(scene.textOf("deepScanStatus"),
                 QStringLiteral("1 of 2 files · 0 tagged"));
  }

  // The status counts the folder's files, every level down.
  void statusCounts() {
    Scene scene;
    QVERIFY(scene.open());
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.ui.tap(scene.find("deepScanButton"));
    QVERIFY(ended.wait(10000));
    QTRY_COMPARE(scene.textOf("deepScanStatus"),
                 QStringLiteral("2 of 2 files · 1 tagged"));
    scene.ui.shot(QStringLiteral("scanned"));
  }

  // Redo all asks first: No changes nothing, Yes starts over.
  void redoAllAsksFirst() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* redo = scene.find("redoAllButton");
    QVERIFY(redo);
    scene.ui.tap(redo);
    QQuickItem* no = scene.find("redoAllDialogNo");
    QVERIFY(no);
    QTRY_VERIFY(no->isVisible());
    scene.ui.shot(QStringLiteral("redo-dialog"));
    scene.ui.tap(no);
    QTRY_VERIFY(!no->isVisible());
    QVERIFY(!scene.scan.running());
    QVERIFY(!scene.backupKept());

    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.ui.tap(redo);
    QQuickItem* yes = scene.find("redoAllDialogYes");
    QVERIFY(yes);
    QTRY_VERIFY(yes->isVisible());
    scene.ui.tap(yes);
    QVERIFY(ended.wait(10000));
    QVERIFY(scene.backupKept());
  }

  // Without rule34's key, a line says only the tags inside the files are
  // read.
  void noKeyLineShows() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* line = scene.find("deepScanNoKey");
    QVERIFY(line);
    QVERIFY(line->isVisible());
    QCOMPARE(line->property("text").toString(),
             QStringLiteral("No rule34 key: only the tags inside the files"));
  }
};

QTEST_MAIN(TestUiTagScanSettings)
#include "tst_ui_tagscansettings.moc"
