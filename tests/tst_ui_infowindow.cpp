// SPDX-License-Identifier: BSD-3-Clause

// The one info window (InfoWindow.qml) as the finger uses it, on the real
// reader and the real files of tests/data/media: the header read off the
// GUI thread, a section closed to its peek and opened again, a row and the
// whole page copied, an empty page, and closing.

#include <stl/fileinfo/field.h>

#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QPointF>
#include <QQuickItem>
#include <QSize>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "preferences.h"
#include "uiharness.h"

namespace {

/** A file of tests/data/media, as the window gets it. */
QUrl media(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral(TESTS_DATA_DIR "/media/") +
                             QLatin1String(name));
}

/** The window on source, opened. */
QObject* openOn(UiHarness& ui, const QUrl& source) {
  QObject* window =
      ui.loadPopup(QStringLiteral("MediaPlayer"), QStringLiteral("InfoWindow"),
                   {{QStringLiteral("source"), source}});
  if (window != nullptr) QMetaObject::invokeMethod(window, "open");
  return window;
}

/** Whether the item named name is there and shows. */
bool shows(const UiHarness& ui, const QString& name) {
  const QQuickItem* item = ui.find(name);
  return item != nullptr && item->isVisible();
}

/** "<prefix>-<section>[-<index>]", the window's names for the tests. */
QString named(const char* prefix, stl::fileinfo::Section section,
              int index = -1) {
  const QString name = QStringLiteral("%1-%2")
                           .arg(QLatin1String(prefix))
                           .arg(static_cast<int>(section));
  return index < 0 ? name : QStringLiteral("%1-%2").arg(name).arg(index);
}

}  // namespace

class TestUiInfoWindow : public QObject {
  Q_OBJECT

  // The app's singleton (main()'s in the app): the dialogs' glass reads it.
  owl::core::Preferences prefs_{nullptr};

  /** The window on the H.264 test video, once its page is there; null
   * when it can't be made or its page never comes. */
  static QObject* openVideo(UiHarness& ui) {
    QObject* window = openOn(ui, media("h264_sdr.mp4"));
    if (window == nullptr) return nullptr;
    // FFmpeg's probe on a worker: up to some seconds on a busy runner.
    const bool read = QTest::qWaitFor(
        [&ui] {
          return !shows(ui, QStringLiteral("infoBusy")) &&
                 shows(ui, QStringLiteral("infoTitle"));
        },
        20000);
    return read ? window : nullptr;
  }

 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
  }

  // Opened on a video: its tags' title, its sections, nothing empty.
  void showsTheVideosPage() {
    UiHarness ui;
    QObject* window = openVideo(ui);
    QVERIFY(window);
    ui.shot(QStringLiteral("video"));
    QCOMPARE(ui.find(QStringLiteral("infoTitle"))->property("text").toString(),
             QStringLiteral("Test pattern"));
    QVERIFY(shows(ui, named("infoSection", stl::fileinfo::Section::kVideo)));
    QVERIFY(shows(ui, named("infoSection", stl::fileinfo::Section::kFile)));
    QVERIFY(!shows(ui, QStringLiteral("infoEmpty")));
  }

  // A tap on a section's header closes it to its peek; another opens it.
  void aSectionClosesToItsPeek() {
    UiHarness ui;
    QVERIFY(openVideo(ui));
    const QString header = named("infoSection", stl::fileinfo::Section::kVideo);
    const QString row = named("infoRow", stl::fileinfo::Section::kVideo, 0);
    const QString peek = named("infoPeek", stl::fileinfo::Section::kVideo);
    const bool wasOpen = shows(ui, row);
    // Open, a section shows no peek; closed, its line.
    QCOMPARE(ui.find(peek)->property("text").toString().isEmpty(), wasOpen);
    ui.tap(ui.find(header));
    QTRY_COMPARE(shows(ui, row), !wasOpen);
    QCOMPARE(ui.find(peek)->property("text").toString().isEmpty(), !wasOpen);
    ui.shot(QStringLiteral("flipped"));
    ui.tap(ui.find(header));
    QTRY_COMPARE(shows(ui, row), wasOpen);
  }

  // A tap on a row copies its value, and a toast says so.
  void aTapCopiesARow() {
    UiHarness ui;
    QVERIFY(openVideo(ui));
    const QString row = named("infoRow", stl::fileinfo::Section::kVideo, 0);
    if (!shows(ui, row)) {
      ui.tap(ui.find(named("infoSection", stl::fileinfo::Section::kVideo)));
      QTRY_VERIFY(shows(ui, row));
    }
    const QString value =
        ui.find(named("infoValue", stl::fileinfo::Section::kVideo, 0))
            ->property("text")
            .toString();
    QVERIFY(!value.isEmpty());
    QGuiApplication::clipboard()->clear();
    ui.tap(ui.find(row));
    QTRY_COMPARE(QGuiApplication::clipboard()->text(), value);
    QTRY_VERIFY(shows(ui, QStringLiteral("infoToast")));
    ui.shot(QStringLiteral("copied"));
  }

  // "Copy all": the whole page, closed sections too.
  void copyAllCopiesThePage() {
    UiHarness ui;
    QVERIFY(openVideo(ui));
    QGuiApplication::clipboard()->clear();
    ui.tap(ui.find(QStringLiteral("infoCopyAll")));
    QTRY_VERIFY(QGuiApplication::clipboard()->text().startsWith(
        QStringLiteral("Test pattern\n")));
    QVERIFY(QGuiApplication::clipboard()->text().contains(
        QStringLiteral("\n\nFile\n")));
    QTRY_VERIFY(shows(ui, QStringLiteral("infoToast")));
  }

  // A file that isn't there: said so, nothing to copy.
  void aMissingFileShowsNothing() {
    UiHarness ui;
    QVERIFY(openOn(ui, media("does-not-exist.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(shows(ui, QStringLiteral("infoEmpty")), 20000);
    QVERIFY(!shows(ui, QStringLiteral("infoTitle")));
    QVERIFY(!ui.find(QStringLiteral("infoCopyAll"))->isEnabled());
  }

  // In landscape the window is short: it stays inside the screen, and what
  // is under its bar scrolls up and down under the finger.
  void scrollsInLandscape() {
    UiHarness ui(QSize(802, 360));
    QObject* window = openVideo(ui);
    QVERIFY(window);
    QQuickItem* scroll = ui.find(QStringLiteral("infoScroll"));
    QVERIFY(scroll);
    QVERIFY(window->property("height").toReal() <= 360 - 64);
    QVERIFY2(scroll->property("contentHeight").toReal() > scroll->height(),
             "the page fits: nothing to scroll");
    ui.drag(scroll, QPointF(0, -150));
    QTRY_VERIFY(scroll->property("contentY").toReal() > 0);
    ui.shot(QStringLiteral("scrolled"));
  }

  // The ✕ closes the window.
  void closeCloses() {
    UiHarness ui;
    QObject* window = openVideo(ui);
    QVERIFY(window);
    ui.tap(ui.find(QStringLiteral("infoClose")));
    QTRY_VERIFY(!window->property("opened").toBool());
  }
};

QTEST_MAIN(TestUiInfoWindow)
#include "tst_ui_infowindow.moc"
