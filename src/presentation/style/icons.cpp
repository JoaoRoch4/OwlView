// SPDX-License-Identifier: BSD-3-Clause

#include "icons.h"

#include <QBuffer>
#include <QFile>
#include <QIODevice>
#include <QImageReader>
#include <QPainter>
#include <QQmlEngine>
#include <QStringList>
#include <algorithm>

#include "colors.h"
#include "resourceaddresses.h"

namespace owl::presentation::style {

namespace {

/** The file an icon's URL names, as QFile opens it; empty for any other. */
QString fileOf(const QUrl& source) {
  if (source.scheme() == QLatin1String("qrc")) return u':' + source.path();
  return source.toLocalFile();
}

/** One colour in a URL, its alpha too: "ff21a1de". */
QString codeOf(const QColor& color) {
  return color.name(QColor::HexArgb).sliced(1);
}

QColor colorOf(QStringView code) { return QColor(u'#' + code.toString()); }

QUrl urlOf(const QString& colors, const QString& file) {
  return QUrl(QStringLiteral(OWL_ICON_URL) + colors + u'/' + file);
}

}  // namespace

Icons::Icons(QObject* parent) : QObject(parent) {}

Icons* Icons::create(QQmlEngine* engine, QJSEngine* scripts) {
  Q_UNUSED(scripts)
  // Here, not in main(): whoever loads the QML (the app, a test) has it.
  engine->addImageProvider(QStringLiteral(OWL_ICON_PROVIDER), new IconProvider);
  return new Icons(engine);
}

QUrl Icons::painted(const QUrl& source, const QColor& edge,
                    const QColor& fill) const {
  const QString file = fileOf(source);
  if (file.isEmpty() || (edge == Colors::pair(Colors::IconEdgeColor).dark &&
                         fill == Colors::pair(Colors::IconFillColor).dark)) {
    return source;
  }
  return urlOf(codeOf(edge) + u'-' + codeOf(fill), file);
}

QUrl Icons::inked(const QUrl& source, const QColor& ink) const {
  const QString file = fileOf(source);
  return file.isEmpty() ? source : urlOf(codeOf(ink), file);
}

QByteArray paintedSvg(const QByteArray& svg, const QColor& edge,
                      const QColor& fill) {
  // Both looked for before either is written: a theme's edge may be the
  // other's own colour.
  const QByteArray blue =
      Colors::pair(Colors::IconEdgeColor).dark.name().toUtf8().toUpper();
  const QByteArray purple =
      Colors::pair(Colors::IconFillColor).dark.name().toUtf8().toUpper();
  QByteArray painted;
  painted.reserve(svg.size());
  for (qsizetype at = 0; at < svg.size();) {
    const QByteArray here =
        svg.sliced(at, std::min(blue.size(), svg.size() - at));
    if (here.front() == '#' && here.toUpper() == blue) {
      painted += edge.name().toUtf8();
      at += blue.size();
    } else if (here.front() == '#' && here.toUpper() == purple) {
      painted += fill.name().toUtf8();
      at += purple.size();
    } else {
      painted += here.front();
      ++at;
    }
  }
  return painted;
}

IconProvider::IconProvider()
    : QQuickImageProvider(QQmlImageProviderBase::Image) {}

QImage IconProvider::requestImage(const QString& id, QSize* size,
                                  const QSize& requested) {
  const qsizetype slash = id.indexOf(u'/');
  if (slash < 0) return QImage();
  QFile file(id.sliced(slash + 1));
  if (!file.open(QIODevice::ReadOnly)) return QImage();
  QByteArray svg = file.readAll();
  const QStringList colors = id.first(slash).split(u'-');
  const bool one_ink = colors.size() == 1;
  if (!one_ink) {
    svg = paintedSvg(svg, colorOf(colors.at(0)), colorOf(colors.at(1)));
  }
  QBuffer buffer(&svg);
  buffer.open(QIODevice::ReadOnly);
  QImageReader reader(&buffer, "svg");
  const QSize drawn = reader.size();
  if (size != nullptr) *size = drawn;
  // As large as asked, its shape kept, like any SVG in an Image.
  if (!requested.isEmpty()) {
    reader.setScaledSize(drawn.scaled(requested, Qt::KeepAspectRatio));
  }
  QImage image = reader.read();
  if (one_ink && !image.isNull()) {
    QPainter painter(&image);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), colorOf(colors.at(0)));
  }
  return image;
}

}  // namespace owl::presentation::style

#include "moc_icons.cpp"  // IWYU pragma: keep
