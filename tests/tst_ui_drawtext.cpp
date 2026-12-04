// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QDesktopServices>
#include <QFont>
#include <QObject>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "colors.h"
#include "drawtext.h"
#include "preferences.h"
#include "textvalues.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// Texts as the app draws them (DrawnText): QML only passes the kind.
const QByteArray kScene =
    "import QtQuick\n"
    "import MediaPlayer\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    width: 360\n"
    "    height: 802\n"
    "    Column {\n"
    "        spacing: 24\n"
    "        DrawnText {\n"
    "            objectName: \"body\"\n"
    "            look: BodyText\n"
    "            text: \"A body\"\n"
    "        }\n"
    "        DrawnText {\n"
    "            objectName: \"link\"\n"
    "            look: BodyText\n"
    "            textFormat: Text.StyledText\n"
    "            text: BodyText.inLink(\"https://example.org/a\", \"open\")\n"
    "        }\n"
    "        DrawnText {\n"
    "            objectName: \"marked\"\n"
    "            look: MarkedText\n"
    "            text: \"Marked\"\n"
    "        }\n"
    "        DrawnText {\n"
    "            objectName: \"badge\"\n"
    "            look: BadgeText\n"
    "            text: \"1080p\"\n"
    "        }\n"
    "        DrawnText {\n"
    "            objectName: \"label\"\n"
    "            look: LabelText\n"
    "            text: \"Section\"\n"
    "        }\n"
    "        Text {\n"
    "            objectName: \"plain\"\n"
    "            text: \"No kind yet\"\n"
    "        }\n"
    "    }\n"
    "}\n";

QColor colorOf(const QQuickItem* item, const char* property = "color") {
  return item->property(property).value<QColor>();
}

QFont fontOf(const QQuickItem* item) {
  return item->property("font").value<QFont>();
}

// The text item under root (itself included) that shows text.
QQuickItem* textItem(QQuickItem* root, const QString& text) {
  if (root == nullptr) return nullptr;
  if (root->inherits("QQuickText") && root->property("text").toString() == text)
    return root;
  for (QQuickItem* child : root->childItems()) {
    if (QQuickItem* found = textItem(child, text)) return found;
  }
  return nullptr;
}

}  // namespace

// Catches what Qt.openUrlExternally opens (QDesktopServices' handler), so a
// tap on a link opens nothing on the machine running the test.
class LinkCatcher : public QObject {
  Q_OBJECT

 public:
  QUrl opened;

 public slots:
  void open(const QUrl& url) { opened = url; }
};

// Every text drawn as a kind of DrawText (the user's requests of
// 2026-11-29): its font, colour, mark and shadow from TextValues, drawn again
// as the theme changes ("ou só redesenha o text"), its links opened by a tap.
class TestUiDrawText : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    // As main.cpp, before any text is made.
    owl::presentation::style::DrawText::drawEveryTextAsCurves();
  }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Each text takes its kind's look: the font and the ink, the mark behind
  // a marked one, the shadow under a badge, nothing extra on a body.
  void aTextTakesItsKindsLook() {
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));

    QQuickItem* body = ui.find(QStringLiteral("body"));
    QVERIFY(body);
    QCOMPARE(fontOf(body).pixelSize(),
             owl::presentation::style::TextValues::kBodySize);
    QCOMPARE(colorOf(body),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryColor)
                 .dark);
    QCOMPARE(body->opacity(), 1.0);
    QQuickItem* bodyMark = UiHarness::inside(body, QStringLiteral("textMark"));
    QVERIFY(bodyMark);
    QVERIFY(!bodyMark->isVisible());

    QQuickItem* label = ui.find(QStringLiteral("label"));
    QVERIFY(label);
    QCOMPARE(fontOf(label).pixelSize(),
             owl::presentation::style::TextValues::kLabelSize);
    QCOMPARE(fontOf(label).capitalization(), QFont::AllUppercase);
    QCOMPARE(colorOf(label),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryTextColor)
                 .dark);

    QQuickItem* marked = ui.find(QStringLiteral("marked"));
    QVERIFY(marked);
    QQuickItem* mark = UiHarness::inside(marked, QStringLiteral("textMark"));
    QVERIFY(mark);
    QVERIFY(mark->isVisible());
    QCOMPARE(colorOf(mark).rgb(),
             owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::VulkanViolet)
                 .rgb());
    QCOMPARE(mark->property("radius").toReal(),
             owl::presentation::style::TextValues::kMarkRadius);
    // The mark's room around the letters.
    QCOMPARE(marked->property("padding").toReal(),
             owl::presentation::style::TextValues::kMarkPadding);
    QCOMPARE(mark->width(), marked->width());

    QQuickItem* badge = ui.find(QStringLiteral("badge"));
    QVERIFY(badge);
    QCOMPARE(colorOf(badge), QColor(Qt::white));
    auto* badgeLayer = badge->property("layer").value<QObject*>();
    QVERIFY(badgeLayer);
    QVERIFY(badgeLayer->property("enabled").toBool());
    auto* bodyLayer = body->property("layer").value<QObject*>();
    QVERIFY(bodyLayer);
    QVERIFY(!bodyLayer->property("enabled").toBool());
    ui.shot(QStringLiteral("dark"));
  }

  // A theme change draws every text again from the light version: the
  // navy ink, links in the indigo, the mist as the mark; the badge stays
  // white over its picture. And back.
  void theThemeDrawsTheTextAgain() {
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    QQuickItem* body = ui.find(QStringLiteral("body"));
    QQuickItem* link = ui.find(QStringLiteral("link"));
    QQuickItem* marked = ui.find(QStringLiteral("marked"));
    QQuickItem* badge = ui.find(QStringLiteral("badge"));
    QVERIFY(body && link && marked && badge);
    QCOMPARE(colorOf(link, "linkColor"),
             owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::VulkanMist));

    prefs.setTheme(owl::core::Preferences::Light);
    QTRY_COMPARE(colorOf(body), owl::presentation::style::Colors::of(
                                    owl::presentation::style::Colors::Navy));
    QTRY_COMPARE(colorOf(link, "linkColor"),
                 owl::presentation::style::Colors::of(
                     owl::presentation::style::Colors::VulkanIndigo));
    QTRY_COMPARE(colorOf(UiHarness::inside(marked, QStringLiteral("textMark"))),
                 owl::presentation::style::Colors::of(
                     owl::presentation::style::Colors::VulkanMist));
    QCOMPARE(colorOf(badge), QColor(Qt::white));
    QCOMPARE(fontOf(body).pixelSize(),
             owl::presentation::style::TextValues::kBodySize);
    ui.shot(QStringLiteral("light"));

    prefs.setTheme(owl::core::Preferences::Dark);
    QTRY_COMPARE(colorOf(body), QColor(Qt::white));
  }

  // Every text is drawn as its TrueType curves (Text.CurveRendering), a
  // kind's and one no kind draws yet alike: no glyph in pixels.
  void everyTextIsDrawnAsCurves() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    for (const char* name : {"body", "label", "badge", "plain"}) {
      QQuickItem* text = ui.find(QString::fromLatin1(name));
      QVERIFY2(text, name);
      // Text.CurveRendering (QQuickText::RenderType's third).
      QCOMPARE(text->property("renderType").toInt(), 2);
    }
  }

  // The app's own texts take their kinds (the migration of 2026-11-29): a
  // section's label is a LabelText, a setting a BodyText over a
  // CaptionText, each drawn again in the light version as the theme
  // changes. A setting's name sits inside its button and keeps the
  // button's weight, as when the QML only said its size.
  void theAppsTextsTakeTheirKinds() {
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    UiHarness ui;
    QQuickItem* section =
        ui.load(QStringLiteral("MediaPlayer"), QStringLiteral("SectionLabel"),
                {{QStringLiteral("text"), QStringLiteral("Videos")}});
    QVERIFY(section);
    QCOMPARE(fontOf(section).pixelSize(),
             owl::presentation::style::TextValues::kLabelSize);
    QCOMPARE(fontOf(section).capitalization(), QFont::AllUppercase);
    QCOMPARE(fontOf(section).weight(), QFont::Medium);
    QCOMPARE(colorOf(section),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryTextColor)
                 .dark);
    prefs.setTheme(owl::core::Preferences::Light);
    QTRY_COMPARE(colorOf(section),
                 owl::presentation::style::Colors::pair(
                     owl::presentation::style::Colors::SecondaryTextColor)
                     .light);
    ui.shot(QStringLiteral("section"));

    prefs.setTheme(owl::core::Preferences::Dark);
    UiHarness settings;
    QQuickItem* toggle = settings.load(
        QStringLiteral("MediaPlayer"), QStringLiteral("SettingsToggle"),
        {{QStringLiteral("label"), QStringLiteral("Autoplay")},
         {QStringLiteral("subtitle"), QStringLiteral("The next one plays")}});
    QVERIFY(toggle);
    QQuickItem* name = textItem(toggle, QStringLiteral("Autoplay"));
    QQuickItem* subtitle =
        textItem(toggle, QStringLiteral("The next one plays"));
    QVERIFY(name && subtitle);
    QCOMPARE(fontOf(name).pixelSize(),
             owl::presentation::style::TextValues::kBodySize);
    QCOMPARE(fontOf(name).weight(), fontOf(toggle).weight());
    QCOMPARE(fontOf(subtitle).pixelSize(),
             owl::presentation::style::TextValues::kCaptionSize);
    QCOMPARE(colorOf(name),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryColor)
                 .dark);
    QCOMPARE(colorOf(subtitle),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryTextColor)
                 .dark);
    prefs.setTheme(owl::core::Preferences::Light);
    QTRY_COMPARE(colorOf(name),
                 owl::presentation::style::Colors::pair(
                     owl::presentation::style::Colors::SecondaryColor)
                     .light);
    QTRY_COMPARE(colorOf(subtitle),
                 owl::presentation::style::Colors::pair(
                     owl::presentation::style::Colors::SecondaryTextColor)
                     .light);
    settings.shot(QStringLiteral("toggle"));
  }

  // A tap on a link opens it outside the app.
  void aTapOnALinkOpensIt() {
    owl::core::Preferences prefs(nullptr);
    LinkCatcher catcher;
    QDesktopServices::setUrlHandler(QStringLiteral("https"), &catcher, "open");
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    QQuickItem* link = ui.find(QStringLiteral("link"));
    QVERIFY(link);
    // StyledText: the piece became a link of four letters, not its tags.
    QVERIFY(link->property("contentWidth").toReal() <
            fontOf(link).pixelSize() * 6);
    ui.tap(link);
    QTRY_COMPARE(catcher.opened, QUrl(QStringLiteral("https://example.org/a")));
    QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
  }
};

QTEST_MAIN(TestUiDrawText)
#include "tst_ui_drawtext.moc"
