// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QFont>
#include <QObject>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "colors.h"
#include "draw.h"
#include "drawtext.h"
#include "preferences.h"
#include "textvalues.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// A kind of the test's own, with letters half see-through and the whole
// text at 80 %: no kind of the app is (yet).
class SeeThroughText : public DrawText {
 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::body; }
  const TextValues::Style& style() const override {
    static constexpr TextValues::Style kStyle{
        .size = TextValues::kBodySize, .transparency = 0.5, .opacity = 0.8};
    return kStyle;
  }
};

}  // namespace

// Every text, as a kind of Draw (the user's request of 2026-11-29), each
// value read from TextValues' constexpr tables: the dark one and its light
// version, which the theme picks as it changes ("ou só redesenha o text").
class TestDrawText : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Every kind is a DrawText, and a Draw; none is a window.
  void theKindsAreTextsAndDraws() {
    Preferences prefs(nullptr);
    DisplayText display;
    TitleText title;
    NameText name;
    BodyText body;
    SecondaryText secondary;
    LabelText label;
    CaptionText caption;
    BadgeText badge;
    LinkText link;
    MarkedText marked;
    MonoText mono;
    for (QObject* kind :
         {static_cast<QObject*>(&display), static_cast<QObject*>(&title),
          static_cast<QObject*>(&name), static_cast<QObject*>(&body),
          static_cast<QObject*>(&secondary), static_cast<QObject*>(&label),
          static_cast<QObject*>(&caption), static_cast<QObject*>(&badge),
          static_cast<QObject*>(&link), static_cast<QObject*>(&marked),
          static_cast<QObject*>(&mono)}) {
      QVERIFY(qobject_cast<DrawText*>(kind) != nullptr);
      QVERIFY(qobject_cast<Draw*>(kind) != nullptr);
      QVERIFY(!kind->inherits("DrawWindows"));
    }
  }

  // Each kind's font, from its style: the sizes the QML wrote by hand, the
  // display bold, the title medium, the label uppercase and spaced as QML
  // spaces (absolute px), the link underlined, the mono text monospace.
  void eachKindHasItsFont() {
    Preferences prefs(nullptr);
    prefs.setTheme(Preferences::Dark);
    const DisplayText display;
    const TitleText title;
    const BodyText body;
    const SecondaryText secondary;
    const LabelText label;
    const CaptionText caption;
    const BadgeText badge;
    const LinkText link;
    const MonoText mono;
    QCOMPARE(display.font().pixelSize(), TextValues::kDisplaySize);
    QCOMPARE(title.font().pixelSize(), 18);
    QCOMPARE(body.font().pixelSize(), 15);
    QCOMPARE(body.size(), TextValues::kBodySize);
    QCOMPARE(secondary.size(), 14);
    QCOMPARE(label.size(), 13);
    QCOMPARE(caption.size(), 12);
    QCOMPARE(badge.size(), 11);

    QVERIFY(display.bold());
    QCOMPARE(title.weight(), int(QFont::Medium));
    QVERIFY(!title.bold());
    QVERIFY(!body.bold());
    QVERIFY(!body.italic());

    QCOMPARE(label.font().capitalization(), QFont::AllUppercase);
    QCOMPARE(label.font().letterSpacingType(), QFont::AbsoluteSpacing);
    // QFont keeps it in 1/64 px (QFixed): 0.78 comes back as 0.78125.
    QVERIFY(qAbs(label.font().letterSpacing() - TextValues::kLabelSpacing) <=
            1.0 / 64);
    QCOMPARE(label.letterSpacing(), 0.78);

    QVERIFY(link.underline());
    QVERIFY(link.font().underline());
    QVERIFY(!body.font().underline());
    QVERIFY(!body.strikeout());

    QCOMPARE(mono.font().styleHint(), QFont::Monospace);
    QVERIFY(mono.font().families().contains(QStringLiteral("monospace")));
    QVERIFY(!body.font().families().contains(QStringLiteral("monospace")));
  }

  // In dark the white ink, grey for what is second, the mist for links,
  // a see-through violet mark; Draw's colour is the letters'.
  void theDarkTable() {
    Preferences prefs(nullptr);
    prefs.setTheme(Preferences::Dark);
    const BodyText body;
    const SecondaryText secondary;
    const LinkText link;
    const MarkedText marked;
    QCOMPARE(body.color(), Colors::pair(Colors::SecondaryColor).dark);
    QCOMPARE(body.tone(), body.color());
    QCOMPARE(secondary.color(), Colors::pair(Colors::SecondaryTextColor).dark);
    QCOMPARE(link.color(), Colors::of(Colors::VulkanMist));
    QCOMPARE(body.linkColor(), Colors::of(Colors::VulkanMist));
    QVERIFY(marked.marked());
    QVERIFY(!body.marked());
    QCOMPARE(body.markColor().alpha(), 0);
    QCOMPARE(marked.markColor().rgb(), Colors::of(Colors::VulkanViolet).rgb());
    QVERIFY(marked.markColor().alphaF() < 1);
    QVERIFY(marked.markColor().alphaF() > 0);
    // The mark's corners are Draw's radius.
    QCOMPARE(marked.radius(), TextValues::kMarkRadius);
  }

  // The light version, as the theme changes: every kind says so (the text
  // is drawn again), the navy ink, links in the indigo, the mist as an
  // opaque mark; and back.
  void theThemePicksTheLightVersion() {
    Preferences prefs(nullptr);
    prefs.setTheme(Preferences::Dark);
    BodyText body;
    LinkText link;
    MarkedText marked;
    QSignalSpy changed(&body, &Draw::styleChanged);
    prefs.setTheme(Preferences::Light);
    QVERIFY(changed.count() >= 1);
    QCOMPARE(&body.style(), &TextValues::kLight.body);
    QCOMPARE(body.color(), Colors::pair(Colors::SecondaryColor).light);
    QCOMPARE(body.color(), Colors::of(Colors::Navy));
    QCOMPARE(link.color(), Colors::of(Colors::VulkanIndigo));
    QCOMPARE(body.linkColor(), Colors::of(Colors::VulkanIndigo));
    QCOMPARE(marked.markColor(), Colors::of(Colors::VulkanMist));
    // The sizes stay.
    QCOMPARE(body.size(), TextValues::kBodySize);

    prefs.setTheme(Preferences::Dark);
    QCOMPARE(&body.style(), &TextValues::kDark.body);
    QCOMPARE(body.color(), QColor(Qt::white));
  }

  // A badge stands over a picture: white in both themes, with a shadow
  // (Draw's) as dark in light as in dark; a body text lies flat.
  void aBadgeStandsOverAPicture() {
    Preferences prefs(nullptr);
    prefs.setTheme(Preferences::Dark);
    const BadgeText badge;
    const BodyText body;
    QVERIFY(badge.depth() > 0);
    QVERIFY(badge.shadowBlur() > 0);
    QVERIFY(badge.shadowColor().alpha() > 0);
    QCOMPARE(body.depth(), 0.0);
    QCOMPARE(body.shadowColor().alpha(), 0);
    const qreal darkStrength = badge.shadowStrength();

    prefs.setTheme(Preferences::Light);
    QCOMPARE(badge.color(), QColor(Qt::white));
    QVERIFY(badge.shadowStrength() > darkStrength);
    QVERIFY(badge.shadowColor().alpha() > 0);
  }

  // Every style of both tables is drawn as its curves (CurveRendering, the
  // user's choice of 2026-11-29); QML reads it.
  void everyStyleIsVector() {
    Preferences prefs(nullptr);
    for (TextValues::Style TextValues::Theme::* style : TextValues::kAll) {
      QVERIFY((TextValues::kDark.*style).vector);
      QVERIFY((TextValues::kLight.*style).vector);
    }
    const BodyText body;
    QVERIFY(body.vector());
    QVERIFY(body.property("vector").toBool());
  }

  // Transparency is the letters' (their colour's alpha); opacity the whole
  // text's, left to the item.
  void transparencyAndOpacity() {
    Preferences prefs(nullptr);
    prefs.setTheme(Preferences::Dark);
    const SeeThroughText text;
    QCOMPARE(text.transparency(), 0.5);
    QCOMPARE(text.opacity(), 0.8);
    QVERIFY(qAbs(text.color().alphaF() - 0.5) < 0.01);
    QCOMPARE(text.color().rgb(), QColor(Qt::white).rgb());
    const BodyText body;
    QCOMPARE(body.color().alpha(), 255);
    QCOMPARE(body.opacity(), 1.0);
  }

  // The pieces escape their text: a file's name is never markup.
  void thePiecesEscapeTheirText() {
    Preferences prefs(nullptr);
    const BodyText body;
    QCOMPARE(body.inBold(QStringLiteral("a<b>")),
             QStringLiteral("<b>a&lt;b&gt;</b>"));
    QCOMPARE(body.inItalic(QStringLiteral("x")), QStringLiteral("<i>x</i>"));
    QCOMPARE(body.inUnderline(QStringLiteral("x")), QStringLiteral("<u>x</u>"));
    QCOMPARE(body.inStrikeout(QStringLiteral("x")), QStringLiteral("<s>x</s>"));
    QCOMPARE(body.inColor(QStringLiteral("x&y"), QColor(255, 0, 0)),
             QStringLiteral("<font color=\"#ff0000\">x&amp;y</font>"));
    QCOMPARE(body.inColor(QStringLiteral("x"), QColor(255, 0, 0, 128)),
             QStringLiteral("<font color=\"#80ff0000\">x</font>"));
    QCOMPARE(
        body.inLink(QStringLiteral("https://e.org/?a=1&b=\"2\""),
                    QStringLiteral("open")),
        QStringLiteral(
            "<a href=\"https://e.org/?a=1&amp;b=&quot;2&quot;\">open</a>"));
    // No text: the address shows.
    QCOMPARE(body.inLink(QStringLiteral("https://e.org"), QString()),
             QStringLiteral("<a href=\"https://e.org\">https://e.org</a>"));
  }

  // QML reads them as properties.
  void qmlReadsThemAsProperties() {
    Preferences prefs(nullptr);
    prefs.setTheme(Preferences::Dark);
    const LabelText label;
    QCOMPARE(label.property("size").toInt(), 13);
    QCOMPARE(label.property("font").value<QFont>().pixelSize(), 13);
    QCOMPARE(label.property("color").value<QColor>(),
             Colors::pair(Colors::SecondaryTextColor).dark);
    QCOMPARE(label.property("markPadding").toReal(), TextValues::kMarkPadding);
    QCOMPARE(label.property("bold").toBool(), false);
  }
};

QTEST_MAIN(TestDrawText)
#include "tst_drawtext.moc"
