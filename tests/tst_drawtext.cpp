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
#include <memory>
#include <vector>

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
class SeeThroughText : public owl::presentation::style::DrawText {
 public:
  using owl::presentation::style::DrawText::DrawText;
  StyleOf styleOf() const override {
    return &owl::presentation::style::TextValues::Theme::body;
  }
  const owl::presentation::style::TextValues::Style& style() const override {
    static constexpr owl::presentation::style::TextValues::Style kStyle{
        .size = owl::presentation::style::TextValues::kBodySize,
        .transparency = 0.5,
        .opacity = 0.8};
    return kStyle;
  }
};

// One of each kind, in the order of TextValues::kAll.
std::vector<std::unique_ptr<owl::presentation::style::DrawText>> everyKind() {
  std::vector<std::unique_ptr<owl::presentation::style::DrawText>> kinds;
  kinds.push_back(std::make_unique<owl::presentation::style::DisplayText>());
  kinds.push_back(std::make_unique<owl::presentation::style::PromptText>());
  kinds.push_back(std::make_unique<owl::presentation::style::TitleText>());
  kinds.push_back(std::make_unique<owl::presentation::style::HeadingText>());
  kinds.push_back(std::make_unique<owl::presentation::style::NameText>());
  kinds.push_back(std::make_unique<owl::presentation::style::StrongNameText>());
  kinds.push_back(std::make_unique<owl::presentation::style::BodyText>());
  kinds.push_back(std::make_unique<owl::presentation::style::HintText>());
  kinds.push_back(std::make_unique<owl::presentation::style::SubheadText>());
  kinds.push_back(std::make_unique<owl::presentation::style::ButtonText>());
  kinds.push_back(std::make_unique<owl::presentation::style::SmallText>());
  kinds.push_back(std::make_unique<owl::presentation::style::SecondaryText>());
  kinds.push_back(std::make_unique<owl::presentation::style::ActionText>());
  kinds.push_back(std::make_unique<owl::presentation::style::DetailText>());
  kinds.push_back(std::make_unique<owl::presentation::style::ChipText>());
  kinds.push_back(std::make_unique<owl::presentation::style::TabText>());
  kinds.push_back(std::make_unique<owl::presentation::style::LabelText>());
  kinds.push_back(std::make_unique<owl::presentation::style::MonoText>());
  kinds.push_back(std::make_unique<owl::presentation::style::CaptionText>());
  kinds.push_back(std::make_unique<owl::presentation::style::FigureText>());
  kinds.push_back(std::make_unique<owl::presentation::style::NewBadgeText>());
  kinds.push_back(std::make_unique<owl::presentation::style::LinkText>());
  kinds.push_back(std::make_unique<owl::presentation::style::MarkedText>());
  kinds.push_back(std::make_unique<owl::presentation::style::BadgeText>());
  kinds.push_back(std::make_unique<owl::presentation::style::PictureText>());
  kinds.push_back(
      std::make_unique<owl::presentation::style::SmallPictureText>());
  kinds.push_back(std::make_unique<owl::presentation::style::ToastText>());
  kinds.push_back(std::make_unique<owl::presentation::style::ClockText>());
  kinds.push_back(std::make_unique<owl::presentation::style::SmallClockText>());
  kinds.push_back(std::make_unique<owl::presentation::style::TagText>());
  kinds.push_back(
      std::make_unique<owl::presentation::style::PictureCaptionText>());
  kinds.push_back(std::make_unique<owl::presentation::style::DurationText>());
  kinds.push_back(std::make_unique<owl::presentation::style::CoverCountText>());
  kinds.push_back(std::make_unique<owl::presentation::style::GestureText>());
  kinds.push_back(std::make_unique<owl::presentation::style::CountText>());
  kinds.push_back(std::make_unique<owl::presentation::style::SmallCountText>());
  return kinds;
}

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

  // Every kind is a DrawText, and a Draw; none is a window. Each draws its
  // own style of the table, in its order, and every style has its kind.
  void theKindsAreTextsAndDraws() {
    owl::core::Preferences prefs(nullptr);
    const std::vector<std::unique_ptr<owl::presentation::style::DrawText>>
        kinds = everyKind();
    QCOMPARE(kinds.size(), owl::presentation::style::TextValues::kStyles);
    for (std::size_t i = 0; i < kinds.size(); ++i) {
      QVERIFY(qobject_cast<owl::presentation::style::Draw*>(kinds[i].get()) !=
              nullptr);
      QVERIFY(!kinds[i]->inherits("owl::presentation::style::DrawWindows"));
      QVERIFY(kinds[i]->styleOf() ==
              owl::presentation::style::TextValues::kAll[i]);
    }
  }

  // Each kind's font, from its style: the sizes the QML wrote by hand, the
  // Home's title medium, a dialog's title plain and a panel's bold, the
  // label uppercase and spaced as QML spaces (absolute px), the link
  // underlined, the mono text monospace, a duration's digits tabular.
  void eachKindHasItsFont() {
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    const owl::presentation::style::DisplayText display;
    const owl::presentation::style::TitleText title;
    const owl::presentation::style::HeadingText heading;
    const owl::presentation::style::FigureText figure;
    const owl::presentation::style::BodyText body;
    const owl::presentation::style::SecondaryText secondary;
    const owl::presentation::style::LabelText label;
    const owl::presentation::style::CaptionText caption;
    const owl::presentation::style::BadgeText badge;
    const owl::presentation::style::LinkText link;
    const owl::presentation::style::MonoText mono;
    QCOMPARE(display.font().pixelSize(),
             owl::presentation::style::TextValues::kDisplaySize);
    QCOMPARE(title.font().pixelSize(), 18);
    QCOMPARE(body.font().pixelSize(), 15);
    QCOMPARE(body.size(), owl::presentation::style::TextValues::kBodySize);
    QCOMPARE(secondary.size(), 14);
    QCOMPARE(label.size(), 13);
    QCOMPARE(caption.size(), 12);
    QCOMPARE(badge.size(), 11);

    QCOMPARE(display.weight(), int(QFont::Medium));
    QCOMPARE(display.font().weight(), QFont::Medium);
    QCOMPARE(title.weight(), int(QFont::Normal));
    QVERIFY(!title.bold());
    QVERIFY(heading.bold());
    QCOMPARE(heading.size(), title.size());
    QVERIFY(!body.bold());
    QVERIFY(!body.italic());

    QCOMPARE(label.font().capitalization(), QFont::AllUppercase);
    QCOMPARE(label.font().letterSpacingType(), QFont::AbsoluteSpacing);
    // QFont keeps it in 1/64 px (QFixed): 0.78 comes back as 0.78125.
    QVERIFY(qAbs(label.font().letterSpacing() -
                 owl::presentation::style::TextValues::kLabelSpacing) <=
            1.0 / 64);
    QCOMPARE(label.letterSpacing(), 0.78);

    QVERIFY(link.underline());
    QVERIFY(link.font().underline());
    QVERIFY(!body.font().underline());
    QVERIFY(!body.strikeout());

    QVERIFY(figure.tabular());
    QVERIFY(figure.font().isFeatureSet(QFont::Tag("tnum")));
    QCOMPARE(figure.font().featureValue(QFont::Tag("tnum")), 1u);
    QVERIFY(!body.font().isFeatureSet(QFont::Tag("tnum")));

    QCOMPARE(mono.font().styleHint(), QFont::Monospace);
    QVERIFY(mono.font().families().contains(QStringLiteral("monospace")));
    QVERIFY(!body.font().families().contains(QStringLiteral("monospace")));
  }

  // A kind's font sets only what its style says differs from a plain text,
  // as the QML's font.pixelSize lines did: a Label resolves the rest where
  // it sits (a Material button's weight), a Text takes the app's.
  void aFontSaysOnlyWhatItsStyleDoes() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::BodyText body;
    const owl::presentation::style::HeadingText heading;
    const owl::presentation::style::LabelText label;
    const QFont plain = body.font();
    QVERIFY((plain.resolveMask() & QFont::SizeResolved) != 0);
    QCOMPARE(plain.resolveMask() &
                 (QFont::WeightResolved | QFont::StyleResolved |
                  QFont::UnderlineResolved | QFont::StrikeOutResolved |
                  QFont::CapitalizationResolved | QFont::LetterSpacingResolved |
                  QFont::FamiliesResolved | QFont::FeaturesResolved),
             0u);
    QVERIFY((heading.font().resolveMask() & QFont::WeightResolved) != 0);
    QVERIFY((label.font().resolveMask() & QFont::CapitalizationResolved) != 0);
    QVERIFY((label.font().resolveMask() & QFont::LetterSpacingResolved) != 0);
  }

  // A state's colour, the same letters: what is chosen or current, what is
  // second, what is not chosen, an error, the highlight; in the theme's
  // half, or over a picture the dark one in both themes.
  void theStatesColours() {
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    const owl::presentation::style::SmallText small;
    const owl::presentation::style::LabelText label;
    const owl::presentation::style::PictureText picture;
    QCOMPARE(small.color(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryColor)
                 .dark);
    QCOMPARE(small.dimColor(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::DimTextColor)
                 .dark);
    QCOMPARE(small.errorColor(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::ErrorColor)
                 .dark);
    QCOMPARE(small.highlightColor(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::HighlightColor)
                 .dark);
    QCOMPARE(small.quietColor(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryTextColor)
                 .dark);
    QCOMPARE(label.color(), label.quietColor());
    QCOMPARE(label.strongColor(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryColor)
                 .dark);
    QCOMPARE(small.property("dimColor").value<QColor>(), small.dimColor());

    prefs.setTheme(owl::core::Preferences::Light);
    QCOMPARE(small.dimColor(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::DimTextColor)
                 .light);
    QCOMPARE(small.errorColor(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::ErrorColor)
                 .light);
    QVERIFY(picture.overPicture());
    QVERIFY(!small.overPicture());
    QCOMPARE(picture.color(), QColor(Qt::white));
    QCOMPARE(picture.dimColor(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::DimTextColor)
                 .dark);
    QCOMPARE(picture.errorColor(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::ErrorColor)
                 .dark);
  }

  // In dark the white ink, grey for what is second, the mist for links,
  // a see-through violet mark; Draw's colour is the letters'.
  void theDarkTable() {
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    const owl::presentation::style::BodyText body;
    const owl::presentation::style::SecondaryText secondary;
    const owl::presentation::style::LinkText link;
    const owl::presentation::style::MarkedText marked;
    QCOMPARE(body.color(), owl::presentation::style::Colors::pair(
                               owl::presentation::style::Colors::SecondaryColor)
                               .dark);
    QCOMPARE(body.tone(), body.color());
    QCOMPARE(secondary.color(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryTextColor)
                 .dark);
    QCOMPARE(link.color(), owl::presentation::style::Colors::of(
                               owl::presentation::style::Colors::VulkanMist));
    QCOMPARE(body.linkColor(),
             owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::VulkanMist));
    QVERIFY(marked.marked());
    QVERIFY(!body.marked());
    QCOMPARE(body.markColor().alpha(), 0);
    QCOMPARE(marked.markColor().rgb(),
             owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::VulkanViolet)
                 .rgb());
    QVERIFY(marked.markColor().alphaF() < 1);
    QVERIFY(marked.markColor().alphaF() > 0);
    // The mark's corners are Draw's radius.
    QCOMPARE(marked.radius(),
             owl::presentation::style::TextValues::kMarkRadius);
  }

  // The light version, as the theme changes: every kind says so (the text
  // is drawn again), the navy ink, links in the indigo, the mist as an
  // opaque mark; and back.
  void theThemePicksTheLightVersion() {
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    owl::presentation::style::BodyText body;
    owl::presentation::style::LinkText link;
    owl::presentation::style::MarkedText marked;
    QSignalSpy changed(&body, &owl::presentation::style::Draw::styleChanged);
    prefs.setTheme(owl::core::Preferences::Light);
    QVERIFY(changed.count() >= 1);
    QCOMPARE(&body.style(), &owl::presentation::style::TextValues::kLight.body);
    QCOMPARE(body.color(), owl::presentation::style::Colors::pair(
                               owl::presentation::style::Colors::SecondaryColor)
                               .light);
    QCOMPARE(body.color(), owl::presentation::style::Colors::of(
                               owl::presentation::style::Colors::Navy));
    QCOMPARE(link.color(), owl::presentation::style::Colors::of(
                               owl::presentation::style::Colors::VulkanIndigo));
    QCOMPARE(body.linkColor(),
             owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::VulkanIndigo));
    QCOMPARE(marked.markColor(),
             owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::VulkanMist));
    // The sizes stay.
    QCOMPARE(body.size(), owl::presentation::style::TextValues::kBodySize);

    prefs.setTheme(owl::core::Preferences::Dark);
    QCOMPARE(&body.style(), &owl::presentation::style::TextValues::kDark.body);
    QCOMPARE(body.color(), QColor(Qt::white));
  }

  // A badge stands over a picture: white in both themes, with a shadow
  // (Draw's) as dark in light as in dark; a body text lies flat.
  void aBadgeStandsOverAPicture() {
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    const owl::presentation::style::BadgeText badge;
    const owl::presentation::style::BodyText body;
    QVERIFY(badge.depth() > 0);
    QVERIFY(badge.shadowBlur() > 0);
    QVERIFY(badge.shadowColor().alpha() > 0);
    QCOMPARE(body.depth(), 0.0);
    QCOMPARE(body.shadowColor().alpha(), 0);
    const qreal darkStrength = badge.shadowStrength();

    prefs.setTheme(owl::core::Preferences::Light);
    QCOMPARE(badge.color(), QColor(Qt::white));
    QVERIFY(badge.shadowStrength() > darkStrength);
    QVERIFY(badge.shadowColor().alpha() > 0);
  }

  // Every style of both tables is drawn as its curves (CurveRendering, the
  // user's choice of 2026-11-29); QML reads it.
  void everyStyleIsVector() {
    owl::core::Preferences prefs(nullptr);
    for (owl::presentation::style::TextValues::Style
             owl::presentation::style::TextValues::Theme::* style :
         owl::presentation::style::TextValues::kAll) {
      QVERIFY((owl::presentation::style::TextValues::kDark.*style).vector);
      QVERIFY((owl::presentation::style::TextValues::kLight.*style).vector);
    }
    const owl::presentation::style::BodyText body;
    QVERIFY(body.vector());
    QVERIFY(body.property("vector").toBool());
  }

  // Transparency is the letters' (their colour's alpha); opacity the whole
  // text's, left to the item.
  void transparencyAndOpacity() {
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    const SeeThroughText text;
    QCOMPARE(text.transparency(), 0.5);
    QCOMPARE(text.opacity(), 0.8);
    QVERIFY(qAbs(text.color().alphaF() - 0.5) < 0.01);
    QCOMPARE(text.color().rgb(), QColor(Qt::white).rgb());
    const owl::presentation::style::BodyText body;
    QCOMPARE(body.color().alpha(), 255);
    QCOMPARE(body.opacity(), 1.0);
  }

  // The pieces escape their text: a file's name is never markup.
  void thePiecesEscapeTheirText() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::BodyText body;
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
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Dark);
    const owl::presentation::style::LabelText label;
    QCOMPARE(label.property("size").toInt(), 13);
    QCOMPARE(label.property("font").value<QFont>().pixelSize(), 13);
    QCOMPARE(label.property("color").value<QColor>(),
             owl::presentation::style::Colors::pair(
                 owl::presentation::style::Colors::SecondaryTextColor)
                 .dark);
    QCOMPARE(label.property("markPadding").toReal(),
             owl::presentation::style::TextValues::kMarkPadding);
    QCOMPARE(label.property("bold").toBool(), false);
  }
};

QTEST_MAIN(TestDrawText)
#include "tst_drawtext.moc"
