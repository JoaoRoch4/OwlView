// SPDX-License-Identifier: BSD-3-Clause

#ifndef LIFTEDFRAMES_H
#define LIFTEDFRAMES_H

#include <QHash>
#include <QObject>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QSharedPointer>
#include <QTimer>
#include <QUrl>

namespace owl::media::thumbs {

/**
 * The picture a held thumbnail's video had when the finger lifted, for the
 * thumbnail to go on showing it, as the Image Board Helper's cover does. It is
 * what was on screen: the scene graph draws the video's item once more into an
 * image, so nothing is decoded again. The item has to live until settled().
 */
class LiftedFrames : public QObject {
  Q_OBJECT

 public:
  /** How long a picture is waited for: a window hidden meanwhile draws none. */
  static constexpr int kWaitMs = 150;

  explicit LiftedFrames(QObject* parent = nullptr);

  /** Keeps what picture shows as source's; settled() follows, always. */
  void take(QQuickItem* picture, const QUrl& source);
  /** Between take() and its settled(). */
  [[nodiscard]] bool taking() const { return !taking_.isNull(); }
  /** The picture under way isn't wanted any more: no settled(). */
  void abandon();
  /** source's picture, for an Image with no sourceSize; empty for none. */
  [[nodiscard]] QUrl of(const QUrl& source) const;
  void drop(const QUrl& source) { frames_.remove(source); }
  [[nodiscard]] QList<QUrl> sources() const { return frames_.keys(); }

 signals:
  /** The picture came, or won't. */
  void settled();

 private:
  void settle();

  QSharedPointer<QQuickItemGrabResult> taking_;
  QUrl source_; /**< taking_'s. */
  QTimer wait_;
  /** The pictures live as long as their results. */
  QHash<QUrl, QSharedPointer<QQuickItemGrabResult>> frames_;
};

}  // namespace owl::media::thumbs

#endif  // LIFTEDFRAMES_H
