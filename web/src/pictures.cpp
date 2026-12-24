// SPDX-License-Identifier: BSD-3-Clause

#include "pictures.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QUrl>
#include <cmath>
#include <numbers>

namespace owl::shell {

namespace {

quint32 seedOf(const QString& name) {
  quint32 seed = 2166136261U;
  for (const QChar one : name) seed = (seed ^ one.unicode()) * 16777619U;
  return seed;
}

}  // namespace

QImage picture(const QString& encoded, QSize within) {
  const QString of = QUrl::fromPercentEncoding(encoded.toUtf8());
  static const QRegularExpression kShape(
      QStringLiteral("\\?shape=(\\d+)x(\\d+)$"));
  const QRegularExpressionMatch shape = kShape.match(of);
  QSize size = shape.hasMatch()
                   ? QSize(shape.captured(1).toInt(), shape.captured(2).toInt())
                   : QSize(640, 360);
  size.scale(within, Qt::KeepAspectRatioByExpanding);
  QImage made(size, QImage::Format_RGB32);
  QRandomGenerator dice(
      seedOf(shape.hasMatch() ? of.first(shape.capturedStart()) : of));
  const double hue = dice.generateDouble();
  const auto shade = [&](double turn, double saturation, double light) {
    double whole = 0;
    return QColor::fromHslF(
        static_cast<float>(std::modf(hue + turn + 1, &whole)),
        static_cast<float>(saturation), static_cast<float>(light));
  };
  const double width = size.width();
  const double height = size.height();
  QPainter painter(&made);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(Qt::NoPen);
  QLinearGradient sky(0, 0, 0, height);
  sky.setColorAt(0, shade(0, 0.55, 0.22));
  sky.setColorAt(1, shade(0.09, 0.75, 0.62));
  painter.fillRect(made.rect(), sky);
  // The sun, then the hills in front of it, the nearest the darkest.
  const double radius = std::min(width, height) * (0.09 + dice.bounded(0.08));
  painter.setBrush(shade(0.12, 0.9, 0.82));
  painter.drawEllipse(QPointF(width * (0.2 + dice.bounded(0.6)),
                              height * (0.25 + dice.bounded(0.2))),
                      radius, radius);
  for (int hill = 0; hill < 4; ++hill) {
    const double base = height * (0.52 + 0.12 * hill);
    const double swell = height * (0.05 + dice.bounded(0.07));
    const double turns = 1 + dice.bounded(2.0);
    const double start = dice.bounded(2 * std::numbers::pi);
    QPainterPath line(QPointF(0, height));
    for (int step = 0; step <= 48; ++step) {
      const double at = step / 48.0;
      line.lineTo(
          width * at,
          base + swell * std::sin(start + at * turns * 2 * std::numbers::pi));
    }
    line.lineTo(width, height);
    painter.setBrush(shade(-0.04 * hill, 0.45, 0.42 - 0.09 * hill));
    painter.drawPath(line);
  }
  return made;
}

QImage Pictures::requestImage(const QString& id, QSize* size,
                              const QSize& requested) {
  QSize within = requested;
  if (within.width() <= 0) within.setWidth(1);
  if (within.height() <= 0) within.setHeight(1);
  if (within.width() == 1 && within.height() == 1) within = {480, 480};
  QImage made = picture(id, within);
  if (size) *size = made.size();
  return made;
}

}  // namespace owl::shell
