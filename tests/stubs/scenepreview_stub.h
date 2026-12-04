// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCENEPREVIEW_STUB_H
#define SCENEPREVIEW_STUB_H

#include <qqmlregistration.h>

#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>

namespace owl::media::thumbs {

// The screen tests' ScenePreview (src/scenepreview.h): the held thumbnail's
// preview as QML reads it, with no frames (the real one grabs them through
// Android's decoder).
class ScenePreview : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QUrl source READ source NOTIFY sourceChanged FINAL)
  Q_PROPERTY(QUrl frame READ frame NOTIFY frameChanged FINAL)
  Q_PROPERTY(qreal position READ position NOTIFY frameChanged FINAL)
  Q_PROPERTY(QString time READ time NOTIFY frameChanged FINAL)
  Q_PROPERTY(bool playing READ playing NOTIFY sourceChanged FINAL)
  Q_PROPERTY(double fps READ fps NOTIFY sourceChanged FINAL)
  Q_PROPERTY(bool mainPlaying READ mainPlaying WRITE setMainPlaying NOTIFY
                 mainPlayingChanged FINAL)

 public:
  using QObject::QObject;

  QUrl source() const { return source_; }
  QUrl frame() const { return {}; }
  qreal position() const { return 0; }
  QString time() const { return {}; }
  bool playing() const { return playing_; }
  double fps() const { return 0; }
  bool mainPlaying() const { return main_playing_; }
  void setMainPlaying(bool playing) {
    if (playing == main_playing_) return;
    main_playing_ = playing;
    emit mainPlayingChanged();
  }

  Q_INVOKABLE void start(const QUrl& source) {
    source_ = source;
    playing_ = plays_on_start;
    ++starts;
    emit sourceChanged();
  }
  Q_INVOKABLE void stop() {
    source_.clear();
    playing_ = false;
    ++stops;
    emit sourceChanged();
  }
  Q_INVOKABLE void keepPlace(const QUrl& source, qint64 position_ms) {
    kept_source = source;
    kept_ms = position_ms;
    ++keeps;
    places_.insert(source, position_ms);
    emit placeKept(source, position_ms);
  }
  Q_INVOKABLE qint64 placeOf(const QUrl& source) const {
    return places_.value(source, -1);
  }

  // A test's: start() plays the video itself (Preferences' Play), and how
  // many times each came.
  bool plays_on_start = false;
  int starts = 0;
  int stops = 0;
  // The last keepPlace(), and how many came.
  QUrl kept_source;
  qint64 kept_ms = -1;
  int keeps = 0;

 signals:
  void sourceChanged();
  void frameChanged();
  void mainPlayingChanged();
  void placeKept(const QUrl& source, qint64 position_ms);

 private:
  QUrl source_;
  bool playing_ = false;
  bool main_playing_ = false;
  QHash<QUrl, qint64> places_;
};

}  // namespace owl::media::thumbs

#endif  // SCENEPREVIEW_STUB_H
