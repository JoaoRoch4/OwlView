// SPDX-License-Identifier: BSD-3-Clause

#ifndef ICONS_H
#define ICONS_H

#include <qqmlregistration.h>

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QObject>
#include <QQuickImageProvider>
#include <QSize>
#include <QString>
#include <QUrl>

class QJSEngine;
class QQmlEngine;

namespace owl::presentation::style {

/**
 * The app's SVG icons in the theme's colours (the user, 2026-12-23: "faz a
 * troca de cor dos ícones agora"). An icon is drawn once, in white or in the
 * player's blue and purple; a theme names its colours (Colors: IconEdgeColor,
 * IconFillColor, the ink) and every icon follows, with no second file and no
 * effect on the GPU. QML asks through Config.paintIcon, which hands over the
 * colours, so a theme that changes paints them again.
 */
class Icons : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  /** The one of engine, which gets the provider that draws them too. */
  static Icons* create(QQmlEngine* engine, QJSEngine* scripts);

  /**
   * source with its blue as edge and its purple as fill, its other colours
   * as they are; source itself when nothing would change.
   */
  Q_INVOKABLE QUrl painted(const QUrl& source, const QColor& edge,
                           const QColor& fill) const;
  /** source all in ink, its transparency kept. */
  Q_INVOKABLE QUrl inked(const QUrl& source, const QColor& ink) const;

 private:
  explicit Icons(QObject* parent = nullptr);
};

/** An SVG's text with the player's blue as edge and its purple as fill. */
QByteArray paintedSvg(const QByteArray& svg, const QColor& edge,
                      const QColor& fill);

/** Draws what Icons names: `image://icon/<colours>/<file>`. */
class IconProvider : public QQuickImageProvider {
 public:
  IconProvider();
  QImage requestImage(const QString& id, QSize* size,
                      const QSize& requested) override;
};

}  // namespace owl::presentation::style

#endif  // ICONS_H
