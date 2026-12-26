// SPDX-License-Identifier: BSD-3-Clause

// The one info window (InfoWindow.qml) as the finger uses it, on the real
// reader and the real files of tests/data/media: the header read off the
// GUI thread, a section closed to its peek and opened again, a row and the
// whole page copied, an empty page, and closing.

#include <owl/fileinfo/field.h>

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QPointF>
#include <QQuickItem>
#include <QSignalSpy>
#include <QSize>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "emojinames.h"
#include "mediadb.h"
#include "posttags.h"
#include "preferences.h"
#include "tagfile.h"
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
      ui.loadPopup(QStringLiteral("Ui"), QStringLiteral("InfoWindow"),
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
QString named(const char* prefix, owl::fileinfo::Section section,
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
    QVERIFY(shows(ui, named("infoSection", owl::fileinfo::Section::kVideo)));
    QVERIFY(shows(ui, named("infoSection", owl::fileinfo::Section::kFile)));
    QVERIFY(!shows(ui, QStringLiteral("infoEmpty")));
  }

  // `blur on` (the user, 2026-12-26): the title is emoji, and so is the
  // file's name inside its path; the values copied stay the real ones.
  void theNamesAreEmojiWhileBlurred() {
    UiHarness ui;
    QVERIFY(openVideo(ui));
    // Straight to the File section, which a tap would first scroll to.
    QVERIFY(QMetaObject::invokeMethod(
        ui.find(named("infoSection", owl::fileinfo::Section::kFile)),
        "clicked"));
    const auto text = [&ui](const QString& name) {
      const QQuickItem* item = ui.find(name);
      return item ? item->property("text").toString() : QString();
    };
    const auto values = [&text] {
      QStringList all;
      for (int row = 0; row < 40; ++row) {
        all.append(
            text(named("infoValue", owl::fileinfo::Section::kFile, row)));
      }
      return all.join(QLatin1Char('\n'));
    };
    const QString file = QStringLiteral("h264_sdr.mp4");
    QTRY_VERIFY(values().contains(file));
    const QString title = text(QStringLiteral("infoTitle"));
    prefs_.setBlurThumbs(true);
    const QString hidden = values();
    const QString hidden_title = text(QStringLiteral("infoTitle"));
    prefs_.setBlurThumbs(false);
    QVERIFY2(!hidden.contains(file), qPrintable(hidden));
    QVERIFY(hidden.contains(owl::presentation::ui::emojiName(file)));
    QCOMPARE(hidden_title, owl::presentation::ui::emojiName(title));
    QCOMPARE(text(QStringLiteral("infoTitle")), title);
  }

  // Opened on a picture keeping a post's tags: the Tags section shows,
  // open, each tag a chip with its text.
  void showsThePicturesTags() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("sample.jpg"));
    QVERIFY(
        QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/sample.jpg"), path));
    QFile(path).setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    owl::library::post::PostInfo info;
    info.site = QStringLiteral("rule34");
    info.id = QStringLiteral("19445441");
    info.tags = {{QStringLiteral("creator"), QStringLiteral("some_artist")},
                 {QString(), QStringLiteral("solo")}};
    QVERIFY(owl::library::post::writeTags(path, info));
    UiHarness ui;
    QVERIFY(openOn(ui, QUrl::fromLocalFile(path)));
    const QString section = named("infoSection", owl::fileinfo::Section::kTags);
    QVERIFY(
        QTest::qWaitFor([&ui, &section] { return shows(ui, section); }, 20000));
    ui.shot(QStringLiteral("tags"));
    QStringList chips;
    for (int i = 0; i < 2; ++i) {
      const QString chip = named("infoTag", owl::fileinfo::Section::kTags, i);
      QVERIFY2(shows(ui, chip), qPrintable(chip));
      chips.append(ui.find(chip)->property("modelData").toString());
    }
    QVERIFY2(chips.contains(QStringLiteral("creator:some_artist")),
             qPrintable(chips.join(u',')));
    QVERIFY(chips.contains(QStringLiteral("solo")));
  }

  // A tap on a tag searches for it; a hold picks it, taps pick more, and the
  // foot searches for them all (the user, 2026-12-24).
  void tagsAreSearchedFor() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString path = dir.filePath(QStringLiteral("sample.jpg"));
    QVERIFY(
        QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/sample.jpg"), path));
    QVERIFY(db.putFileTags(path, 1,
                           {{QStringLiteral("character"), QStringLiteral("b")},
                            {QString(), QStringLiteral("solo")},
                            {QString(), QStringLiteral("long_hair")}}));
    UiHarness ui;
    QObject* window = openOn(ui, QUrl::fromLocalFile(path));
    QVERIFY(window);
    QSignalSpy searched(window, SIGNAL(searchFor(QString)));
    QVERIFY(searched.isValid());
    const auto tag = [&ui](int index) {
      return ui.find(named("infoTag", owl::fileinfo::Section::kTags, index));
    };
    const auto name = [&tag](int index) {
      return tag(index)->property("modelData").toString();
    };
    QVERIFY(QTest::qWaitFor(
        [&] { return tag(2) != nullptr && tag(2)->isVisible(); }, 20000));
    const QString first = name(0);
    const QString third = name(2);
    QVERIFY(!shows(ui, QStringLiteral("infoTagFoot")));

    ui.hold(tag(0));
    QTRY_VERIFY(shows(ui, QStringLiteral("infoTagFoot")));
    ui.tap(tag(1));
    ui.tap(tag(2));
    ui.tap(tag(1));  // Not that one after all.
    QTRY_COMPARE(window->property("picked").toStringList(),
                 (QStringList{first, third}));
    ui.shot(QStringLiteral("tags-picked"));
    QCOMPARE(searched.count(), 0);
    ui.tap(ui.find(QStringLiteral("infoTagSearch")));
    QTRY_COMPARE(searched.count(), 1);
    QCOMPARE(searched.at(0).at(0).toString(), first + u' ' + third);

    // Opened again: none picked, and one tap is enough.
    QTRY_VERIFY(!window->property("visible").toBool());
    QMetaObject::invokeMethod(window, "open");
    QVERIFY(QTest::qWaitFor(
        [&] { return tag(2) != nullptr && tag(2)->isVisible(); }, 20000));
    QVERIFY(!shows(ui, QStringLiteral("infoTagFoot")));
    QGuiApplication::clipboard()->clear();
    ui.tap(tag(2));
    QTRY_COMPARE(searched.count(), 2);
    QCOMPARE(searched.at(1).at(0).toString(), third);
    QVERIFY(QGuiApplication::clipboard()->text().isEmpty());
  }

  // A picture with no tags inside it, with tags in the app's database
  // (a folder's scan): the Tags section shows the database's chip.
  void showsTheDatabasesTags() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString path = dir.filePath(QStringLiteral("sample.jpg"));
    QVERIFY(
        QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/sample.jpg"), path));
    QVERIFY(db.putFileTags(
        path, 1, {{QStringLiteral("character"), QStringLiteral("b")}}));
    UiHarness ui;
    QVERIFY(openOn(ui, QUrl::fromLocalFile(path)));
    const QString section = named("infoSection", owl::fileinfo::Section::kTags);
    QVERIFY(
        QTest::qWaitFor([&ui, &section] { return shows(ui, section); }, 20000));
    ui.shot(QStringLiteral("database-tags"));
    const QString chip = named("infoTag", owl::fileinfo::Section::kTags, 0);
    QVERIFY2(shows(ui, chip), qPrintable(chip));
    QCOMPARE(ui.find(chip)->property("modelData").toString(),
             QStringLiteral("character:b"));
  }

  // A tap on a section's header closes it to its peek; another opens it.
  void aSectionClosesToItsPeek() {
    UiHarness ui;
    QVERIFY(openVideo(ui));
    const QString header = named("infoSection", owl::fileinfo::Section::kVideo);
    const QString row = named("infoRow", owl::fileinfo::Section::kVideo, 0);
    const QString peek = named("infoPeek", owl::fileinfo::Section::kVideo);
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
    const QString row = named("infoRow", owl::fileinfo::Section::kVideo, 0);
    if (!shows(ui, row)) {
      ui.tap(ui.find(named("infoSection", owl::fileinfo::Section::kVideo)));
      QTRY_VERIFY(shows(ui, row));
    }
    const QString value =
        ui.find(named("infoValue", owl::fileinfo::Section::kVideo, 0))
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
    // The sections are laid out a frame after the read: wait for them.
    QTRY_VERIFY2(scroll->property("contentHeight").toReal() > scroll->height(),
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
