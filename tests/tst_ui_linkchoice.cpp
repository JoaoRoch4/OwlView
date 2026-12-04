// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "preferences.h"
#include "uiharness.h"

// A web link another app opened (LinkChoice, AutorTodo 2026-11-28: "quando
// abrir um link abre um modal perguntando se é pra baixar ou assistir com
// exceção do IBH") as the finger answers it: Watch plays it, Download
// downloads it, Cancel does neither; each closes the dialog.
class TestUiLinkChoice : public QObject {
  Q_OBJECT

  // The app's singleton: the dialogs' glass reads it (GlassSurface).
  owl::core::Preferences prefs_{nullptr};

  static QUrl link() {
    return QUrl(QStringLiteral("https://example.com/a/clip.mp4"));
  }

  // The dialog, asked about link() with title, its buttons shown.
  static QObject* asked(UiHarness& ui, const QString& title) {
    QObject* dialog = ui.loadPopup(QStringLiteral("MediaPlayer"),
                                   QStringLiteral("LinkChoice"), {});
    if (dialog == nullptr) return nullptr;
    if (!QMetaObject::invokeMethod(dialog, "ask", Q_ARG(QUrl, link()),
                                   Q_ARG(QString, title))) {
      return nullptr;
    }
    return dialog;
  }

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Watch: the link and its title go to the player, and it closes.
  void watchPlaysTheLink() {
    UiHarness ui;
    QObject* dialog = asked(ui, QStringLiteral("A clip"));
    QVERIFY(dialog);
    QTRY_VERIFY(ui.find(QStringLiteral("linkWatch")) &&
                ui.find(QStringLiteral("linkWatch"))->isVisible());
    ui.shot(QStringLiteral("linkchoice"));
    QSignalSpy watch(dialog, SIGNAL(watchChosen(QUrl, QString)));
    QSignalSpy download(dialog, SIGNAL(downloadChosen(QUrl)));
    ui.tap(ui.find(QStringLiteral("linkWatch")));
    QTRY_COMPARE(watch.count(), 1);
    QCOMPARE(watch.at(0).at(0).toUrl(), link());
    QCOMPARE(watch.at(0).at(1).toString(), QStringLiteral("A clip"));
    QCOMPARE(download.count(), 0);
    QTRY_VERIFY(!dialog->property("opened").toBool());
  }

  // Download: the link goes to the downloads, and it closes.
  void downloadDownloadsTheLink() {
    UiHarness ui;
    QObject* dialog = asked(ui, QString());
    QVERIFY(dialog);
    QTRY_VERIFY(ui.find(QStringLiteral("linkDownload")) &&
                ui.find(QStringLiteral("linkDownload"))->isVisible());
    QSignalSpy watch(dialog, SIGNAL(watchChosen(QUrl, QString)));
    QSignalSpy download(dialog, SIGNAL(downloadChosen(QUrl)));
    ui.tap(ui.find(QStringLiteral("linkDownload")));
    QTRY_COMPARE(download.count(), 1);
    QCOMPARE(download.at(0).at(0).toUrl(), link());
    QCOMPARE(watch.count(), 0);
    QTRY_VERIFY(!dialog->property("opened").toBool());
  }

  // Cancel: neither, and it closes.
  void cancelDoesNeither() {
    UiHarness ui;
    QObject* dialog = asked(ui, QString());
    QVERIFY(dialog);
    QTRY_VERIFY(ui.find(QStringLiteral("linkCancel")) &&
                ui.find(QStringLiteral("linkCancel"))->isVisible());
    QSignalSpy watch(dialog, SIGNAL(watchChosen(QUrl, QString)));
    QSignalSpy download(dialog, SIGNAL(downloadChosen(QUrl)));
    ui.tap(ui.find(QStringLiteral("linkCancel")));
    QTRY_VERIFY(!dialog->property("opened").toBool());
    QCOMPARE(watch.count(), 0);
    QCOMPARE(download.count(), 0);
  }
};

QTEST_MAIN(TestUiLinkChoice)
#include "tst_ui_linkchoice.moc"
