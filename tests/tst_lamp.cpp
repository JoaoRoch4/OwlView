// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QList>
#include <QPointF>
#include <QSignalSpy>
#include <QSizeF>
#include <QTest>
#include <cmath>

#include "draw.h"
#include "lamp.h"
#include "render.h"
#include "staticvalues.h"

// The app's one light and its sums (the user's requests of 2026-11-28: a
// universal light from the top right corner, the glow and the shadow
// respecting it; a Lamp, a kind of Draw, with Light, Glow and Shadow; every
// sum in C++ (Render, constexpr, its numbers in StaticValues); a shadow as
// a real one, a range from dark at the edge to nothing, not one colour).
class TestLamp : public QObject {
  Q_OBJECT

  static bool near(QPointF a, QPointF b) {
    return std::abs(a.x() - b.x()) < 1e-9 && std::abs(a.y() - b.y()) < 1e-9;
  }

 private slots:
  // The top right corner; its light travels down and to the left, at 45°.
  void theLampIsAtTheTopRight() {
    QCOMPARE(owl::presentation::style::Lamp::corner(), QPointF(1, 0));
    QVERIFY(owl::presentation::style::Lamp::fromRight());
    const QPointF way = owl::presentation::style::Lamp::direction();
    QVERIFY(way.x() < 0);
    QVERIFY(way.y() > 0);
    QCOMPARE(std::hypot(way.x(), way.y()), 1.0);
    QCOMPARE(-way.x(), way.y());
    QCOMPARE(owl::presentation::style::Lamp::litCorner(QSizeF(200, 100)),
             QPointF(200, 0));
  }

  // A kind of Draw: every kind of it is a Lamp and a Draw, without a shape.
  void theLampIsADraw() {
    owl::presentation::style::Light light;
    owl::presentation::style::Glow glow;
    owl::presentation::style::Shadow shadow;
    for (const owl::presentation::style::Draw* kind :
         {static_cast<const owl::presentation::style::Draw*>(&light),
          static_cast<const owl::presentation::style::Draw*>(&glow),
          static_cast<const owl::presentation::style::Draw*>(&shadow)}) {
      QVERIFY(kind->inherits("owl::presentation::style::Lamp"));
      QVERIFY(qobject_cast<const owl::presentation::style::Lamp*>(kind) !=
              nullptr);
      QCOMPARE(kind->radius(), 0.0);
      QCOMPARE(kind->tone(), QColor(Qt::white));
    }
  }

  // A light on a surface starts at its top right corner, gone reach px
  // along the lamp's way; band of it falls along the whole top.
  void aLightStartsAtTheLampsCorner() {
    owl::presentation::style::Light light;
    QSignalSpy changed(&light, &owl::presentation::style::Draw::styleChanged);
    light.setSize(QSizeF(200, 100));
    light.setReach(100 * std::sqrt(2.0));
    light.setColor(QColor(255, 255, 255, 200));
    QCOMPARE(changed.count(), 3);
    QCOMPARE(light.start(), QPointF(200, 0));
    QVERIFY(near(light.end(), QPointF(100, 100)));
    QVERIFY(owl::presentation::style::Light::band() > 0.5 &&
            owl::presentation::style::Light::band() < 1);
    QCOMPARE(light.bandEnd(), 1.0);  // 141 px down a 100 px surface.
    QVERIFY(light.bandColor().alphaF() > light.cornerColor().alphaF());
    QCOMPARE(light.clearColor().alpha(), 0);
    // The sheen reaches along the shorter side's diagonal.
    owl::presentation::style::Sheen sheen;
    sheen.setSize(QSizeF(200, 100));
    QVERIFY(near(sheen.end(), QPointF(100, 100)));
  }

  // The glows on the lamp's side: the right edge, an edge's glow from the
  // right end, the ground's around the top right corner of the screen.
  void theGlowIsOnTheLampsSide() {
    owl::presentation::style::Glow glow;
    QVERIFY(glow.rightEdge());
    glow.setNear(Qt::red);
    glow.setFar(Qt::blue);
    QCOMPARE(glow.rightColor(), QColor(Qt::red));
    QCOMPARE(glow.leftColor(), QColor(Qt::blue));
    owl::presentation::style::GroundGlow ground;
    ground.setSize(QSizeF(360, 800));
    QCOMPARE(ground.center(), QPointF(360, 0));
    QVERIFY(ground.glowRadius() >= std::hypot(360.0, 800.0));
    QCOMPARE(ground.stops().size(),
             static_cast<qsizetype>(
                 owl::presentation::style::StaticValues::kGroundStops));
  }

  // A shadow as a real one: two layers, the contact shade close under the
  // thing and darker, the cast one away from the lamp; the higher the
  // thing, the further, softer and fainter. None without height.
  void aShadowIsARangeNotAColour() {
    owl::presentation::style::Shadow shadow;
    QVERIFY(shadow.shadows().isEmpty());
    QSignalSpy changed(&shadow, &owl::presentation::style::Draw::styleChanged);
    shadow.setHeight(5);
    QCOMPARE(changed.count(), 1);
    const QList<owl::presentation::style::ShadowLayer> low = shadow.shadows();
    QCOMPARE(low.size(), qsizetype{2});
    const owl::presentation::style::ShadowLayer& contact = low.at(0);
    const owl::presentation::style::ShadowLayer& cast = low.at(1);
    QVERIFY(contact.offset.manhattanLength() < cast.offset.manhattanLength());
    QVERIFY(contact.blur < cast.blur);
    QVERIFY(contact.color.alphaF() > cast.color.alphaF());
    QVERIFY(cast.offset.x() < 0 && cast.offset.y() > 0);
    QCOMPARE(std::hypot(cast.offset.x(), cast.offset.y()), 5.0);
    shadow.setHeight(18);
    const owl::presentation::style::ShadowLayer high = shadow.shadows().at(1);
    QVERIFY(high.offset.y() > cast.offset.y());
    QVERIFY(high.blur > cast.blur);
    QVERIFY(high.color.alphaF() < cast.color.alphaF());
    // Draw's cast shadow is the same layer.
    QCOMPARE(shadow.shadowBlur(), high.blur);
    QCOMPARE(shadow.shadowOffset(), high.offset);
  }

  // The kinds name their heights (StaticValues); the rail's rises as it
  // opens and fades as it slides away.
  void theKindsNameTheirHeights() {
    QCOMPARE(owl::presentation::style::ShadowTile().depth(),
             owl::presentation::style::StaticValues::kTileDepth);
    QCOMPARE(owl::presentation::style::ShadowToast().depth(),
             owl::presentation::style::StaticValues::kToastDepth);
    QCOMPARE(owl::presentation::style::ShadowControls().depth(),
             owl::presentation::style::StaticValues::kControlsDepth);
    QCOMPARE(owl::presentation::style::ShadowBar().depth(),
             owl::presentation::style::StaticValues::kBarDepth);
    owl::presentation::style::ShadowRail rail;
    QCOMPARE(rail.depth(), owl::presentation::style::StaticValues::kRailDepth);
    rail.setOpen(1);
    QCOMPARE(rail.depth(),
             owl::presentation::style::StaticValues::kRailDepth +
                 owl::presentation::style::StaticValues::kRailOpenDepth);
    QCOMPARE(rail.fade(), 1.0);
    rail.setOpen(-0.5);
    QCOMPARE(rail.fade(), 0.5);
  }

  // A surface's shade deepens away from the lamp: darkest at the left.
  void theShadeDeepensAwayFromTheLamp() {
    owl::presentation::style::Shade shade;
    shade.setTo(0.45);
    const QList<owl::presentation::style::GlassStep> stops = shade.stops();
    QCOMPARE(stops.size(),
             static_cast<qsizetype>(
                 owl::presentation::style::StaticValues::kShadeStops));
    QCOMPARE(stops.constFirst().position, 0.0);
    QCOMPARE(stops.constLast().position, 1.0);
    QVERIFY(stops.constFirst().color.alphaF() > stops.at(4).color.alphaF());
    QVERIFY(stops.at(4).color.alphaF() > stops.constLast().color.alphaF());
  }
};

QTEST_MAIN(TestLamp)
#include "tst_lamp.moc"
