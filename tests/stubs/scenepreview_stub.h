// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCENEPREVIEW_STUB_H
#define SCENEPREVIEW_STUB_H

#include <qqmlregistration.h>

#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>

#include "liftedframes.h"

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
  Q_PROPERTY(int places READ places NOTIFY placesChanged FINAL)

 public:
  explicit ScenePreview(QObject* parent = nullptr) : QObject(parent) {
    connect(&lifted_, &LiftedFrames::settled, this, [this] {
      ++places_changed_;
      emit placesChanged();
      stop();
    });
  }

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
  // The real LiftedFrames, so that a test sees the picture it keeps.
  Q_INVOKABLE void stopOn(QQuickItem* picture) {
    if (lifted_.taking()) return;
    if (source_.isEmpty() || placeOf(source_) < 0) {
      stop();
      return;
    }
    lifted_.take(picture, source_);
  }
  Q_INVOKABLE QUrl liftedFrame(const QUrl& source) const {
    return placeOf(source) < 0 ? QUrl() : lifted_.of(source);
  }
  Q_INVOKABLE void stop() {
    lifted_.abandon();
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
    ++places_changed_;
    emit placesChanged();
    emit placeKept(source, position_ms);
  }
  Q_INVOKABLE void liftedAt(const QUrl& source, qint64 position_ms) {
    lifted_ms = position_ms;
    if (position_ms < 1000) return;  // HoldPlaces::kLeastMs.
    places_.insert(source, position_ms);
    ++places_changed_;
    emit placesChanged();
  }
  Q_INVOKABLE void forgetPlace(const QUrl& source) {
    places_.remove(source);
    lifted_.drop(source);
    ++places_changed_;
    emit placesChanged();
  }
  int places() const { return places_changed_; }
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
  qint64 lifted_ms = -1;  // The last liftedAt().
  int keeps = 0;

 signals:
  void sourceChanged();
  void frameChanged();
  void mainPlayingChanged();
  void placeKept(const QUrl& source, qint64 position_ms);
  void placesChanged();

 private:
  QUrl source_;
  bool playing_ = false;
  bool main_playing_ = false;
  QHash<QUrl, qint64> places_;
  int places_changed_ = 0;
  LiftedFrames lifted_;
};

}  // namespace owl::media::thumbs

#endif  // SCENEPREVIEW_STUB_H
