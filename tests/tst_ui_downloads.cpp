// SPDX-License-Identifier: BSD-3-Clause

#include <QClipboard>
#include <QColor>
#include <QDesktopServices>
#include <QDir>
#include <QGuiApplication>
#include <QQmlProperty>
#include <QQuickItem>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "colors.h"
#include "downloadmanager.h"
#include "emojinames.h"
#include "fakeytdlp.h"
#include "posttags.h"
#include "preferences.h"
#include "uiharness.h"

namespace {

int statusAt(const owl::jobs::DownloadManager& downloads, int row) {
  return downloads
      .data(downloads.index(row), owl::jobs::DownloadManager::kStatusRole)
      .toInt();
}

// A download cancelled at once, shown in the Downloads tab.
struct Scene {
  // The app's singleton, which the tab's QML reads (main()'s in the app).
  owl::core::Preferences prefs{nullptr};
  owl::jobs::DownloadManager downloads;
  UiHarness ui;  // After the list: its items go first.

  bool open() {
    if (!downloads.download(QStringLiteral("https://x.test/v"))) return false;
    downloads.cancel(0);
    QQuickItem* view = ui.load(
        QStringLiteral("Ui"), QStringLiteral("DownloadsView"),
        {{QStringLiteral("downloads"), QVariant::fromValue(&downloads)}});
    if (!view) return false;
    // The window's height, as the file browser gives it: a layout's own
    // (implicit) height leaves its list none, and a touch on an entry then
    // falls outside the list's clip.
    view->setHeight(ui.view().height());
    return true;
  }

  QQuickItem* entry() const { return ui.find(QStringLiteral("dl0")); }
};

// Downloads running, held by the fake yt-dlp, shown in the Downloads tab.
struct LiveScene {
  FakeYtDlp ytdlp;  // First: it outlives the runs.
  owl::core::Preferences prefs{nullptr};
  QTemporaryDir dir;
  owl::jobs::DownloadManager downloads;
  UiHarness ui;

  bool open(int count) {
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    for (int i = 0; i < count; ++i) {
      if (!downloads.download(QStringLiteral("https://x.test/v%1").arg(i))) {
        return false;
      }
    }
    QQuickItem* view = ui.load(
        QStringLiteral("Ui"), QStringLiteral("DownloadsView"),
        {{QStringLiteral("downloads"), QVariant::fromValue(&downloads)}});
    if (!view) return false;
    view->setHeight(ui.view().height());
    return QTest::qWaitFor(
        [this, count] {
          int running = 0;
          for (int row = 0; row < count; ++row) {
            if (statusAt(downloads, row) == owl::jobs::DownloadManager::Running)
              ++running;
          }
          return running == count;
        },
        15000);
  }

  QQuickItem* in(int row, const char* name) const {
    QQuickItem* entry = ui.find(QStringLiteral("dl") + QString::number(row));
    return entry ? UiHarness::inside(entry, QLatin1String(name)) : nullptr;
  }
};

// An image board's post, as the script sends it: its page and its tags.
owl::library::post::PostInfo boardPost() {
  owl::library::post::PostInfo info;
  info.site = QStringLiteral("rule34");
  info.id = QStringLiteral("1");
  info.post = QUrl(
      QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1"));
  info.tags = {{QString(), QStringLiteral("landscape")}};
  return info;
}

}  // namespace

// The Downloads tab's ↺ and menu (the user's request of 2026-11-16) as the
// finger uses them.
class TestUiDownloads : public QObject {
  Q_OBJECT

 public slots:
  // QDesktopServices' handler for https while a test asks for it: what the
  // browser would have opened.
  void openUrl(const QUrl& url) { opened_ = url; }

 private:
  QUrl opened_;

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }
  // How many download at once, beside Pause all (the user, 2026-12-27:
  // "coloca um combo de quantas threads pra download", "do lado do
  // download"): it says the number, and a choice sets it.
  void comboShowsAndSets() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* value = scene.ui.find(QStringLiteral("dlMaxRunning-value"));
    QVERIFY(value);
    QCOMPARE(value->property("text").toString(), QStringLiteral("2 at a time"));
    scene.ui.tap(scene.ui.find(QStringLiteral("dlMaxRunning")));
    QQuickItem* four = nullptr;
    QTRY_VERIFY((four = scene.ui.find(QStringLiteral("dlMaxRunning-3"))) !=
                nullptr);
    scene.ui.tap(four);
    QTRY_COMPARE(scene.downloads.property("maxRunning").toInt(), 4);
    QTRY_COMPARE(value->property("text").toString(),
                 QStringLiteral("4 at a time"));
  }

  // `blur on` blurs the downloads' pictures too, and their titles are emoji
  // (the user, 2026-12-26).
  void thePicturesBlur() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.entry());
    QQuickItem* picture =
        UiHarness::inside(scene.entry(), QStringLiteral("thumbBlur"));
    QVERIFY(picture);
    const auto blurred = [picture] {
      return QQmlProperty::read(picture, QStringLiteral("layer.enabled"))
          .toBool();
    };
    QQuickItem* title =
        UiHarness::inside(scene.entry(), QStringLiteral("dlTitle"));
    QVERIFY(title);
    const QString written = title->property("text").toString();
    QVERIFY(!written.isEmpty());
    QVERIFY(!blurred());
    scene.prefs.setBlurThumbs(true);
    QVERIFY(blurred());
    QCOMPARE(title->property("text").toString(),
             owl::presentation::ui::emojiName(written));
    scene.prefs.setBlurThumbs(false);
    QVERIFY(!blurred());
  }

  // The field's button pastes; with something written it is an ✕, which
  // clears it (the user, 2026-12-24).
  void theLinkIsPastedThenCleared() {
    Scene scene;
    QVERIFY(scene.open());
    QGuiApplication::clipboard()->setText(QStringLiteral("https://x.test/a"));
    const QQuickItem* field = scene.ui.find(QStringLiteral("dlLink"));
    QQuickItem* button = scene.ui.find(QStringLiteral("dlLinkButton"));
    QVERIFY(field && button);
    const auto icon = [button] {
      return button->property("source").toUrl().fileName();
    };
    QCOMPARE(icon(), QStringLiteral("paste.svg"));
    scene.ui.tap(button);
    QTRY_COMPARE(field->property("text").toString(),
                 QStringLiteral("https://x.test/a"));
    QCOMPARE(icon(), QStringLiteral("x.svg"));
    scene.ui.tap(button);
    QTRY_COMPARE(field->property("text").toString(), QString());
    QCOMPARE(icon(), QStringLiteral("paste.svg"));
  }

  // A cancelled one wears ↺; a tap queues it again.
  void theRetryButtonQueuesItAgain() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.entry());
    QQuickItem* retry =
        UiHarness::inside(scene.entry(), QStringLiteral("dlRetry"));
    QVERIFY(retry && retry->isVisible());
    scene.ui.shot(QStringLiteral("cancelled"));
    scene.ui.tap(retry);
    // Taken up again: no longer cancelled. Without yt-dlp (the cloud's host)
    // the new run fails at once, so Failed counts too.
    QTRY_VERIFY(statusAt(scene.downloads, 0) !=
                owl::jobs::DownloadManager::Cancelled);
    scene.downloads.cancel(0);
  }

  // Held: the menu offers what applies; Copy link copies its page.
  void theMenuCopiesTheLink() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.entry());
    scene.ui.hold(scene.entry());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("menuCopy")) &&
                scene.ui.find(QStringLiteral("menuCopy"))->isVisible());
    scene.ui.shot(QStringLiteral("menu"));
    QVERIFY(scene.ui.find(QStringLiteral("menuRetry"))->isVisible());
    QVERIFY(!scene.ui.find(QStringLiteral("menuCancel"))->isVisible());
    QVERIFY(!scene.ui.find(QStringLiteral("menuPlay"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("menuCopy")));
    QTRY_COMPARE(QGuiApplication::clipboard()->text(),
                 QStringLiteral("https://x.test/v"));
  }

  // Held: "Remove from the list" takes it off.
  void theMenuRemovesIt() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.entry());
    scene.ui.hold(scene.entry());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("menuRemove")) &&
                scene.ui.find(QStringLiteral("menuRemove"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("menuRemove")));
    QTRY_COMPARE(scene.downloads.rowCount({}), 0);
  }

  // The entry's bar is the overlay, dark in both themes: in light its name
  // and its state stay light, not the theme's navy ink.
  void theBarReadsInLight() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.entry());
    scene.prefs.setTheme(owl::core::Preferences::Light);
    QQuickItem* title =
        UiHarness::inside(scene.entry(), QStringLiteral("dlTitle"));
    QQuickItem* detail =
        UiHarness::inside(scene.entry(), QStringLiteral("dlDetail"));
    QVERIFY(title && detail);
    QTRY_COMPARE(title->property("color").value<QColor>(),
                 owl::presentation::style::Colors::pair(
                     owl::presentation::style::Colors::SecondaryColor)
                     .dark);
    QCOMPARE(detail->property("color").value<QColor>(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::DimTextColor)
                 .dark);
    scene.ui.shot(QStringLiteral("lightBar"));
  }

  // ⏸ on one running pauses it; then ▶ shows in its place.
  void thePauseButtonPausesIt() {
    LiveScene scene;
    QVERIFY(scene.open(1));
    QTRY_VERIFY(scene.in(0, "dlPause") && scene.in(0, "dlPause")->isVisible());
    scene.ui.tap(scene.in(0, "dlPause"));
    QTRY_COMPARE(statusAt(scene.downloads, 0),
                 static_cast<int>(owl::jobs::DownloadManager::Paused));
    QTRY_VERIFY(scene.in(0, "dlResume")->isVisible());
    QVERIFY(!scene.in(0, "dlPause")->isVisible());
    scene.ui.shot(QStringLiteral("paused"));
  }

  // ▶ on one paused takes it up again.
  void theResumeButtonTakesItUp() {
    LiveScene scene;
    QVERIFY(scene.open(1));
    scene.downloads.pause(0);
    QTRY_VERIFY(scene.in(0, "dlResume") &&
                scene.in(0, "dlResume")->isVisible());
    scene.ui.tap(scene.in(0, "dlResume"));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(scene.downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Running), 15000);
  }

  // The header's Pause all, then Resume all.
  void pauseAllPausesEveryOne() {
    LiveScene scene;
    QVERIFY(scene.open(2));
    QQuickItem* all = nullptr;
    QTRY_VERIFY((all = scene.ui.find(QStringLiteral("dlPauseAll"))) &&
                all->isVisible());
    QVERIFY(
        all->property("text").toString().contains(QStringLiteral("Pause all")));
    scene.ui.tap(all);
    QTRY_COMPARE(scene.downloads.property("paused").toInt(), 2);
    QTRY_VERIFY(all->property("text").toString().contains(
        QStringLiteral("Resume all")));
    scene.ui.shot(QStringLiteral("all-paused"));
    scene.ui.tap(all);
    QTRY_COMPARE_WITH_TIMEOUT(scene.downloads.active(), 2, 15000);
  }

  // Held: Pause on one running; on one paused, Resume and Remove.
  void theMenuPausesAndResumes() {
    LiveScene scene;
    QVERIFY(scene.open(1));
    QTRY_VERIFY(scene.ui.find(QStringLiteral("dl0")));
    scene.ui.hold(scene.ui.find(QStringLiteral("dl0")));
    QTRY_VERIFY(scene.ui.find(QStringLiteral("menuPause")) &&
                scene.ui.find(QStringLiteral("menuPause"))->isVisible());
    QVERIFY(!scene.ui.find(QStringLiteral("menuResume"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("menuPause")));
    QTRY_COMPARE(statusAt(scene.downloads, 0),
                 static_cast<int>(owl::jobs::DownloadManager::Paused));
    QTest::qWait(500);  // The menu gone.
    scene.ui.hold(scene.ui.find(QStringLiteral("dl0")));
    QTRY_VERIFY(scene.ui.find(QStringLiteral("menuResume"))->isVisible());
    QVERIFY(scene.ui.find(QStringLiteral("menuRemove"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("menuResume")));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(scene.downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Running), 15000);
  }

  // Held: a post's download offers its page; a tap opens it in the browser.
  void theMenuOpensThePostPage() {
    owl::core::Preferences prefs{nullptr};
    owl::jobs::DownloadManager downloads;
    UiHarness ui;
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v.mp4")),
                            QUrl(), QStringLiteral("rule34 1"), false,
                            boardPost()) > 0);
    downloads.cancel(0);
    QQuickItem* view = ui.load(
        QStringLiteral("Ui"), QStringLiteral("DownloadsView"),
        {{QStringLiteral("downloads"), QVariant::fromValue(&downloads)}});
    QVERIFY(view);
    view->setHeight(ui.view().height());
    QTRY_VERIFY(ui.find(QStringLiteral("dl0")));
    QDesktopServices::setUrlHandler(QStringLiteral("https"), this, "openUrl");
    opened_.clear();
    ui.hold(ui.find(QStringLiteral("dl0")));
    QTRY_VERIFY(ui.find(QStringLiteral("menuPost")) &&
                ui.find(QStringLiteral("menuPost"))->isVisible());
    // It has its post: nothing to fill in.
    QVERIFY(!ui.find(QStringLiteral("menuFillTags"))->isVisible());
    ui.shot(QStringLiteral("postMenu"));
    ui.tap(ui.find(QStringLiteral("menuPost")));
    QTRY_COMPARE(opened_, boardPost().post);
    QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
  }

  // Held: an old download titled `<site> <id>` offers Fill in tags (and no
  // post page); a tap brings its post (gallery-dl, the tests' stand-in).
  void theMenuFillsInTags() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    qputenv("MEDIAPLAYER_GALLERYDL",
            QByteArray(TESTS_DATA_DIR "/gallerydl/fake-gallery-dl.py"));
    qputenv("FAKE_MODE", "ok");
    owl::core::Preferences prefs{nullptr};
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    UiHarness ui;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v")), QUrl(),
                            QStringLiteral("rule34 1"), false) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), 15000);
    QQuickItem* view = ui.load(
        QStringLiteral("Ui"), QStringLiteral("DownloadsView"),
        {{QStringLiteral("downloads"), QVariant::fromValue(&downloads)}});
    QVERIFY(view);
    view->setHeight(ui.view().height());
    QTRY_VERIFY(ui.find(QStringLiteral("dl0")));
    ui.hold(ui.find(QStringLiteral("dl0")));
    QTRY_VERIFY(ui.find(QStringLiteral("menuFillTags")) &&
                ui.find(QStringLiteral("menuFillTags"))->isVisible());
    QVERIFY(!ui.find(QStringLiteral("menuPost"))->isVisible());
    ui.shot(QStringLiteral("fillMenu"));
    ui.tap(ui.find(QStringLiteral("menuFillTags")));
    QTRY_COMPARE_WITH_TIMEOUT(
        downloads.postAt(0),
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1"),
        15000);
    QVERIFY(!downloads.canFillTags(0));
  }

  // ✕ on one paused cancels it.
  void theCrossCancelsAPausedOne() {
    LiveScene scene;
    QVERIFY(scene.open(1));
    scene.downloads.pause(0);
    QTRY_VERIFY(scene.in(0, "dlRemove") &&
                scene.in(0, "dlRemove")->isVisible());
    scene.ui.tap(scene.in(0, "dlRemove"));
    QTRY_COMPARE(statusAt(scene.downloads, 0),
                 static_cast<int>(owl::jobs::DownloadManager::Cancelled));
  }
};

QTEST_MAIN(TestUiDownloads)
#include "tst_ui_downloads.moc"
