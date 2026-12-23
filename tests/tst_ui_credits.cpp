// SPDX-License-Identifier: BSD-3-Clause

#include <QDesktopServices>
#include <QQuickItem>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "preferences.h"
#include "uiharness.h"

namespace {

/** Catches what Qt.openUrlExternally opens: no browser in the tests. */
class Opened : public QObject {
  Q_OBJECT

 public:
  Opened() {
    QDesktopServices::setUrlHandler(QStringLiteral("https"), this, "take");
  }
  ~Opened() override {
    QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
  }

  QUrl last;

 public slots:
  void take(const QUrl& url) { last = url; }
};

}  // namespace

// Settings → Credits (the user, 2026-12-23): SVG Repo's line as they wrote
// it, a link, and Phosphor's credit with the MIT notice.
class TestUiCredits : public QObject {
  Q_OBJECT

 private slots:
  void theCreditsAndTheLicence() {
    owl::core::Preferences prefs(nullptr);
    Opened opened;
    UiHarness ui;
    QQuickItem* page =
        ui.load(QStringLiteral("Ui"), QStringLiteral("CreditsSettings"),
                {{QStringLiteral("width"), 340}});
    QVERIFY(page);
    const QQuickItem* repo = ui.find(QStringLiteral("credit-0"));
    QVERIFY(repo && repo->isVisible());
    QVERIFY(repo->property("text").toString().contains(
        QStringLiteral("Icons from SVG Repo — https://www.svgrepo.com")));
    QVERIFY(!ui.find(QStringLiteral("creditNotice-0"))->isVisible());
    const QQuickItem* phosphor = ui.find(QStringLiteral("credit-1"));
    QVERIFY(phosphor && phosphor->isVisible());
    QVERIFY(phosphor->property("text").toString().contains(
        QStringLiteral("Phosphor Icons (MIT)")));
    const QQuickItem* notice = ui.find(QStringLiteral("creditNotice-1"));
    QVERIFY(notice && notice->isVisible());
    const QString text = notice->property("text").toString();
    QVERIFY(text.contains(QStringLiteral("Copyright (c) 2023 Phosphor Icons")));
    QVERIFY(text.contains(QStringLiteral("shall be included in all copies")));
    QVERIFY(text.contains(QStringLiteral("WITHOUT WARRANTY OF ANY KIND")));
    ui.shot(QStringLiteral("page"));
    // A tap on SVG Repo's line opens its page.
    const QPointF tap = repo->mapToScene(QPointF(20, 10));
    QTest::mouseClick(&ui.view(), Qt::LeftButton, Qt::NoModifier,
                      tap.toPoint());
    QTRY_COMPARE(opened.last, QUrl(QStringLiteral("https://www.svgrepo.com")));
  }
};

QTEST_MAIN(TestUiCredits)
#include "tst_ui_credits.moc"
