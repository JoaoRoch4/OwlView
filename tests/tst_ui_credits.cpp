// SPDX-License-Identifier: BSD-3-Clause

#include <QDesktopServices>
#include <QList>
#include <QPointF>
#include <QQuickItem>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <algorithm>

#include "credits.h"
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

// Settings → Credits (the user, 2026-12-23: "creditos pra todo mundo", "Ai
// poe o link do gh das bibliotecas usadas").
class TestUiCredits : public QObject {
  Q_OBJECT

  owl::core::Preferences prefs_{nullptr};

  static QQuickItem* page(UiHarness& ui) {
    return ui.load(QStringLiteral("Ui"), QStringLiteral("CreditsSettings"),
                   {{QStringLiteral("width"), 340}});
  }
  static QString textOf(const UiHarness& ui, const QString& name) {
    const QQuickItem* item = ui.find(name);
    return item && item->isVisible() ? item->property("text").toString()
                                     : QString();
  }

 private slots:
  // SVG Repo's line as they ask for it, a link; Phosphor's MIT notice opens
  // under its line, and closes.
  void theIconsAndTheLicence() {
    Opened opened;
    UiHarness ui;
    QVERIFY(page(ui));
    QVERIFY(textOf(ui, QStringLiteral("credit-icons-0"))
                .contains(QStringLiteral(
                    "Icons from SVG Repo — https://www.svgrepo.com")));
    QVERIFY(!ui.find(QStringLiteral("creditOpen-icons-0"))->isVisible());
    QVERIFY(textOf(ui, QStringLiteral("credit-icons-1"))
                .contains(QStringLiteral("Phosphor Icons (MIT)")));
    const QString notice = QStringLiteral("creditNotice-icons-1");
    QVERIFY(textOf(ui, notice).isEmpty());
    ui.shot(QStringLiteral("page"));
    QQuickItem* arrow = ui.find(QStringLiteral("creditOpen-icons-1"));
    QVERIFY(arrow);
    ui.tap(arrow);
    const QString text = textOf(ui, notice);
    QVERIFY(text.contains(QStringLiteral("Copyright (c) 2023 Phosphor Icons")));
    QVERIFY(text.contains(QStringLiteral("WITHOUT WARRANTY OF ANY KIND")));
    ui.shot(QStringLiteral("licence"));
    ui.tap(arrow);
    QVERIFY(textOf(ui, notice).isEmpty());
    // A tap on SVG Repo's line opens its page.
    const QPointF tap =
        ui.find(QStringLiteral("credit-icons-0"))->mapToScene(QPointF(20, 10));
    QTest::mouseClick(&ui.view(), Qt::LeftButton, Qt::NoModifier,
                      tap.toPoint());
    QTRY_COMPARE(opened.last, QUrl(QStringLiteral("https://www.svgrepo.com")));
  }

  // Everyone has a line that opens a page, and every licence named has its
  // text built in.
  void everyoneIsThere() {
    using owl::presentation::ui::Credit;
    using owl::presentation::ui::Credits;
    const QList<Credit> all = Credits::app() + Credits::icons() +
                              Credits::pictures() + Credits::sounds() +
                              Credits::programs() + Credits::libraries() +
                              Credits::owners();
    for (const Credit& credit : all) {
      QVERIFY(!credit.text.isEmpty());
      QVERIFY2(credit.licence.isEmpty() ||
                   !Credits::notice(credit.licence).isEmpty(),
               qPrintable(credit.text));
    }
    QVERIFY(Credits::notice(QStringLiteral("nobody")).isEmpty());
  }

  // What youtubedl-android brings along (its .zip.so files) is named too,
  // and every licence a line names is built in.
  void whatComesWithTheProgramsIsNamed() {
    using owl::presentation::ui::Credit;
    using owl::presentation::ui::Credits;
    QStringList all;
    const QList<Credit> programs = Credits::programs();
    for (const Credit& program : programs) {
      all.append(program.text);
      if (program.licence.isEmpty()) continue;
      QVERIFY2(!Credits::notice(program.licence).isEmpty(),
               qPrintable(program.licence));
    }
    const QString text = all.join(u'\n');
    for (const auto name :
         {u"mutagen", u"PyCryptodome", u"QuickJS", u"Apache Commons Compress",
          u"XZ for Java", u"gallery-dl", u"Shizuku", u"Jackson",
          u"kotlinx.coroutines", u"OpenSSL"}) {
      QVERIFY2(text.contains(QStringView(name)),
               qPrintable(QString::fromUtf16(name)));
    }
  }

  // The tools, languages and formats, each with whose it is.
  void theOwnersOfTheNames() {
    UiHarness ui;
    QVERIFY(page(ui));
    const QString google = textOf(ui, QStringLiteral("credit-owners-0"));
    QVERIFY(google.contains(QStringLiteral("Google — Android")));
    QVERIFY(google.contains(QStringLiteral("WebP")));
    QVERIFY(textOf(ui, QStringLiteral("credit-owners-1"))
                .contains(QStringLiteral("Microsoft — GitHub")));
    // Out of ASCII, whole.
    QVERIFY(textOf(ui, QStringLiteral("credit-owners-14"))
                .contains(QStringLiteral("Kristian Høgsberg")));
    QVERIFY(textOf(ui, QStringLiteral("creditsOwners"))
                .contains(QStringLiteral("belongs to its owner")));
  }

  // vcpkg's own list of what this build has: opus from its GitHub.
  void theLibrariesComeFromVcpkg() {
    using owl::presentation::ui::Credits;
    using owl::presentation::ui::Library;
    const QList<Library> all = Credits::built();
    const auto opus =
        std::ranges::find(all, QStringLiteral("opus"), &Library::name);
    QVERIFY(opus != all.end());
    QCOMPARE(opus->url, QStringLiteral("https://github.com/xiph/opus"));
    QVERIFY(!opus->version.isEmpty());
    QVERIFY(!opus->version.contains(u'#'));
    QVERIFY(std::ranges::none_of(all, [](const Library& one) {
      return one.name.startsWith(QStringLiteral("vcpkg-"));
    }));
    UiHarness ui;
    QVERIFY(page(ui));
    QVERIFY(textOf(ui, QStringLiteral("credit-libraries-0"))
                .contains(all.front().name));
    // The author's notice about AI, after everyone.
    const QQuickItem* notice = ui.find(QStringLiteral("creditsAi"));
    QVERIFY(notice && notice->isVisible());
    QVERIFY(notice->property("text").toString().contains(
        QStringLiteral("with the help of AI")));
    const QQuickItem* last = ui.find(QStringLiteral("creditsOwners"));
    QVERIFY(last);
    QVERIFY(notice->mapToScene({}).y() > last->mapToScene({}).y());
  }

  // Hidden (another tab open), the page makes no line at all.
  void hiddenItMakesNothing() {
    UiHarness ui;
    QQuickItem* credits = page(ui);
    QVERIFY(credits);
    QVERIFY(ui.find(QStringLiteral("credit-icons-0")));
    credits->setVisible(false);
    QTRY_VERIFY(!ui.find(QStringLiteral("credit-icons-0")));
  }
};

QTEST_MAIN(TestUiCredits)
#include "tst_ui_credits.moc"
