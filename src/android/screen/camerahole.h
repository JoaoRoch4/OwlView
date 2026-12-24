// SPDX-License-Identifier: BSD-3-Clause

#ifndef CAMERAHOLE_H
#define CAMERAHOLE_H

#include <qqmlregistration.h>

#include <QObject>
#include <QRectF>

#include "owl/external/qt/async/async.h"

namespace owl::android::screen {

/**
 * The front camera's hole in the screen's top edge, as it is held now, in the
 * window's units: what a drawer's header (HeaderRow) keeps its buttons out of
 * (the user, 2026-12-24). Empty with none there: on its side the phone has it
 * on a side, and a desktop has none.
 */
class CameraHole : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(QRectF top READ top NOTIFY topChanged FINAL)

 public:
  using QObject::QObject;

  QRectF top() const { return top_; }
  void setTop(const QRectF& top);

  /** Asks Android again, off the GUI thread: a drawer opened, or turned. */
  Q_INVOKABLE void refresh();

 signals:
  void topChanged();

 private:
  QRectF top_;
  // Last: destroyed first, it waits for the answer it is out for.
  owl::async::Errand errand_{"camera"};
};

}  // namespace owl::android::screen

#endif  // CAMERAHOLE_H
