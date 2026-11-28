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
    QCOMPARE(Lamp::corner(), QPointF(1, 0));
    QVERIFY(Lamp::fromRight());
    const QPointF way = Lamp::direction();
    QVERIFY(way.x() < 0);
    QVERIFY(way.y() > 0);
    QCOMPARE(std::hypot(way.x(), way.y()), 1.0);
    QCOMPARE(-way.x(), way.y());
    QCOMPARE(Lamp::litCorner(QSizeF(200, 100)), QPointF(200, 0));
  }

  // A kind of Draw: every kind of it is a Lamp and a Draw, without a shape.
  void theLampIsADraw() {
    Light light;
    Glow glow;
    Shadow shadow;
    for (const Draw* kind :
         {static_cast<const Draw*>(&light), static_cast<const Draw*>(&glow),
          static_cast<const Draw*>(&shadow)}) {
      QVERIFY(kind->inherits("Lamp"));
      QVERIFY(qobject_cast<const Lamp*>(kind) != nullptr);
      QCOMPARE(kind->radius(), 0.0);
      QCOMPARE(kind->tone(), QColor(Qt::white));
    }
  }

  // A light on a surface starts at its top right corner, gone reach px
  // along the lamp's way; band of it falls along the whole top.
  void aLightStartsAtTheLampsCorner() {
    Light light;
    QSignalSpy changed(&light, &Draw::styleChanged);
    light.setSize(QSizeF(200, 100));
    light.setReach(100 * std::sqrt(2.0));
    light.setColor(QColor(255, 255, 255, 200));
    QCOMPARE(changed.count(), 3);
    QCOMPARE(light.start(), QPointF(200, 0));
    QVERIFY(near(light.end(), QPointF(100, 100)));
    QVERIFY(Light::band() > 0.5 && Light::band() < 1);
    QCOMPARE(light.bandEnd(), 1.0);  // 141 px down a 100 px surface.
    QVERIFY(light.bandColor().alphaF() > light.cornerColor().alphaF());
    QCOMPARE(light.clearColor().alpha(), 0);
    // The sheen reaches along the shorter side's diagonal.
    Sheen sheen;
    sheen.setSize(QSizeF(200, 100));
    QVERIFY(near(sheen.end(), QPointF(100, 100)));
  }

  // The glows on the lamp's side: the right edge, an edge's glow from the
  // right end, the ground's around the top right corner of the screen.
  void theGlowIsOnTheLampsSide() {
    Glow glow;
    QVERIFY(glow.rightEdge());
    glow.setNear(Qt::red);
    glow.setFar(Qt::blue);
    QCOMPARE(glow.rightColor(), QColor(Qt::red));
    QCOMPARE(glow.leftColor(), QColor(Qt::blue));
    GroundGlow ground;
    ground.setSize(QSizeF(360, 800));
    QCOMPARE(ground.center(), QPointF(360, 0));
    QVERIFY(ground.glowRadius() >= std::hypot(360.0, 800.0));
    QCOMPARE(ground.stops().size(),
             static_cast<qsizetype>(StaticValues::kGroundStops));
  }

  // A shadow as a real one: two layers, the contact shade close under the
  // thing and darker, the cast one away from the lamp; the higher the
  // thing, the further, softer and fainter. None without height.
  void aShadowIsARangeNotAColour() {
    Shadow shadow;
    QVERIFY(shadow.shadows().isEmpty());
    QSignalSpy changed(&shadow, &Draw::styleChanged);
    shadow.setHeight(5);
    QCOMPARE(changed.count(), 1);
    const QList<ShadowLayer> low = shadow.shadows();
    QCOMPARE(low.size(), qsizetype{2});
    const ShadowLayer& contact = low.at(0);
    const ShadowLayer& cast = low.at(1);
    QVERIFY(contact.offset.manhattanLength() < cast.offset.manhattanLength());
    QVERIFY(contact.blur < cast.blur);
    QVERIFY(contact.color.alphaF() > cast.color.alphaF());
    QVERIFY(cast.offset.x() < 0 && cast.offset.y() > 0);
    QCOMPARE(std::hypot(cast.offset.x(), cast.offset.y()), 5.0);
    shadow.setHeight(18);
    const ShadowLayer high = shadow.shadows().at(1);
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
    QCOMPARE(ShadowTile().depth(), StaticValues::kTileDepth);
    QCOMPARE(ShadowToast().depth(), StaticValues::kToastDepth);
    QCOMPARE(ShadowControls().depth(), StaticValues::kControlsDepth);
    QCOMPARE(ShadowBar().depth(), StaticValues::kBarDepth);
    ShadowRail rail;
    QCOMPARE(rail.depth(), StaticValues::kRailDepth);
    rail.setOpen(1);
    QCOMPARE(rail.depth(),
             StaticValues::kRailDepth + StaticValues::kRailOpenDepth);
    QCOMPARE(rail.fade(), 1.0);
    rail.setOpen(-0.5);
    QCOMPARE(rail.fade(), 0.5);
  }

  // A surface's shade deepens away from the lamp: darkest at the left.
  void theShadeDeepensAwayFromTheLamp() {
    Shade shade;
    shade.setTo(0.45);
    const QList<GlassStep> stops = shade.stops();
    QCOMPARE(stops.size(), static_cast<qsizetype>(StaticValues::kShadeStops));
    QCOMPARE(stops.constFirst().position, 0.0);
    QCOMPARE(stops.constLast().position, 1.0);
    QVERIFY(stops.constFirst().color.alphaF() > stops.at(4).color.alphaF());
    QVERIFY(stops.at(4).color.alphaF() > stops.constLast().color.alphaF());
  }
};

QTEST_MAIN(TestLamp)
#include "tst_lamp.moc"
