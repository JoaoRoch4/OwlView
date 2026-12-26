// SPDX-License-Identifier: BSD-3-Clause

#ifndef SEEKPREVIEW_STUB_H
#define SEEKPREVIEW_STUB_H

#include <qqmlregistration.h>

#include <QObject>
#include <QUrl>

namespace owl::media::thumbs {

// The screen tests' SeekPreview (src/media/thumbs/seekpreview.h): what the
// seek bar asks of it, with no frames (the real one decodes the video).
class SeekPreview : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QUrl frame READ frame CONSTANT FINAL)

 public:
  using QObject::QObject;

  QUrl frame() const { return {}; }
  Q_INVOKABLE void request(qint64 /*ms*/) {}
  Q_INVOKABLE void clear() {}
};

}  // namespace owl::media::thumbs

#endif  // SEEKPREVIEW_STUB_H
