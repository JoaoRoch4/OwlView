// SPDX-License-Identifier: BSD-3-Clause

#include "render.h"

#include "colors.h"
#include "staticvalues.h"

namespace owl::presentation::style {

// The sums, at compile time.
static_assert(Render::direction().x() < 0 && Render::direction().y() > 0,
              "the lamp at the top right shines down and to the left");
static_assert(Render::litCorner(QSizeF(200, 100)).x() == 200 &&
              Render::litCorner(QSizeF(200, 100)).y() == 0);
static_assert(Render::offsetFor(0).x() == 0 && Render::offsetFor(0).y() == 0);
static_assert(Render::cast(0).alpha == 0 && Render::contact(0).alpha == 0,
              "no depth, no shadow");
// Higher: further, softer, fainter; the contact shade fades faster.
static_assert(Render::cast(18).blur > Render::cast(5).blur);
static_assert(Render::cast(18).alpha < Render::cast(5).alpha);
static_assert(Render::cast(18).offset.y() > Render::cast(5).offset.y());
static_assert(Render::contact(5).alpha > Render::cast(5).alpha);
static_assert(Render::contact(18).alpha / Render::contact(5).alpha <
              Render::cast(18).alpha / Render::cast(5).alpha);
static_assert(Render::contact(10).blur < Render::cast(10).blur);
static_assert(Render::bandEnd(160, 80) == 1);
static_assert(Render::shadeAlphas(0, 0.45)[StaticValues::kShadeStops - 1] == 0,
              "the lamp's side, on the right, the lightest");
static_assert(Render::shadeAlphas(0, 0.45)[0] == 0.45);

QColor Render::share(const QColor& color, qreal share) {
  QColor result = color;
  result.setAlphaF(static_cast<float>(color.alphaF() * share));
  return result;
}

QColor Render::shadowColor(qreal alpha) {
  const bool light = Colors::lightTheme();
  QColor color = light ? Colors::of(Colors::Navy) : QColor(Qt::black);
  color.setAlphaF(static_cast<float>(
      alpha * (light ? StaticValues::kLightThemeShadow : 1.0)));
  return color;
}

QList<ShadowLayer> Render::shadowLayers(qreal depth, qreal strength,
                                        qreal spread) {
  if (depth <= 0) return {};
  QList<ShadowLayer> result;
  for (const Layer& layer : layers(depth, strength, spread)) {
    ShadowLayer drawn;
    drawn.offset = layer.offset;
    drawn.blur = layer.blur;
    drawn.spread = layer.spread;
    drawn.color = shadowColor(layer.alpha);
    result.append(drawn);
  }
  return result;
}

QList<GlassStep> Render::shadeStops(qreal from, qreal to) {
  // The ground's shade colour (Config.shadowColor): the navy over light,
  // ash-50 over dark, a quarter as strong over light.
  const bool light = Colors::lightTheme();
  const QColor tone = Colors::of(light ? Colors::Navy : Colors::Ash50);
  const qreal strength = light ? StaticValues::kLightThemeShade : 1;
  QList<GlassStep> stops;
  const auto alphas = shadeAlphas(from, to);
  for (std::size_t i = 0; i < StaticValues::kShadeStops; ++i) {
    GlassStep stop;
    stop.position = static_cast<qreal>(i) / (StaticValues::kShadeStops - 1);
    stop.color = tone;
    stop.color.setAlphaF(static_cast<float>(alphas[i] * strength));
    stops.append(stop);
  }
  return stops;
}

QList<GlassStep> Render::groundStops() {
  const QColor ink = Colors::of(Colors::SecondaryColor);
  QList<GlassStep> stops;
  for (std::size_t i = 0; i < StaticValues::kGroundStops; ++i) {
    GlassStep stop;
    stop.position = StaticValues::kGroundPositions[i];
    stop.color = ink;
    stop.color.setAlphaF(static_cast<float>(StaticValues::kGroundAlphas[i]));
    stops.append(stop);
  }
  return stops;
}

}  // namespace owl::presentation::style

#include "moc_render.cpp"  // IWYU pragma: keep
