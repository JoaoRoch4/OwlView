// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYERSESSION_STUB_H
#define PLAYERSESSION_STUB_H

#include <qqmlregistration.h>

#include <QObject>
#include <QSize>
#include <QUrl>

#include "neighbours.h"
#include "playqueue.h"

namespace owl::media::playback {

// Stand-ins for what the session holds (StreamBuffer, VideoCover): nothing
// comes from the web, and no thumbnail covers the video.
class SessionStreamStub : public QObject {
  Q_OBJECT
  Q_PROPERTY(qreal reach READ reach CONSTANT FINAL)
  Q_PROPERTY(bool waiting READ waiting CONSTANT FINAL)

 public:
  using QObject::QObject;
  qreal reach() const { return 0; }
  bool waiting() const { return false; }
  Q_INVOKABLE void stopWaiting() {}
};
class SessionCoverStub : public QObject {
  Q_OBJECT
  Q_PROPERTY(QUrl source READ source CONSTANT FINAL)

 public:
  using QObject::QObject;
  QUrl source() const { return {}; }
};

// The screen tests' PlayerSession (src/media/playback/playersession.h): the
// loop modes, which the drawer reads, and what the player's stage and its
// controls read with nothing on the player (the real one needs Qt Multimedia
// and Android). The drawer's taps reach the player through Main.qml, which
// the tests stand in for.
class PlayerSession : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(owl::library::playlist::PlayQueue* queue READ queue CONSTANT FINAL)
  Q_PROPERTY(owl::media::playback::Neighbours* neighbours READ neighbours
                 CONSTANT FINAL)
  Q_PROPERTY(QObject* stream READ stream CONSTANT FINAL)
  Q_PROPERTY(QObject* cover READ cover CONSTANT FINAL)
  Q_PROPERTY(qreal videoAspect READ videoAspect CONSTANT FINAL)
  Q_PROPERTY(QUrl image READ image CONSTANT FINAL)
  Q_PROPERTY(QSize imageSize READ imageSize CONSTANT FINAL)
  Q_PROPERTY(bool imageAnimated READ no CONSTANT FINAL)
  Q_PROPERTY(bool imageVector READ no CONSTANT FINAL)
  Q_PROPERTY(bool imageLong READ no CONSTANT FINAL)
  Q_PROPERTY(bool shuffle MEMBER shuffle_ NOTIFY shuffleChanged FINAL)
  Q_PROPERTY(LoopMode loopMode READ loopMode CONSTANT FINAL)

 public:
  enum LoopMode { LoopOff, LoopOne, LoopAll };
  Q_ENUM(LoopMode)

  using QObject::QObject;

  owl::library::playlist::PlayQueue* queue() const { return nullptr; }
  Neighbours* neighbours() { return &neighbours_; }
  QObject* stream() { return &stream_; }
  QObject* cover() { return &cover_; }
  qreal videoAspect() const { return 0; }
  QUrl image() const { return {}; }
  QSize imageSize() const { return {}; }
  bool no() const { return false; }
  LoopMode loopMode() const { return LoopOff; }

  Q_INVOKABLE void next() {}
  Q_INVOKABLE void previous() {}
  Q_INVOKABLE void cycleLoopMode() {}

 signals:
  void shuffleChanged();

 private:
  Neighbours neighbours_;
  SessionStreamStub stream_;
  SessionCoverStub cover_;
  bool shuffle_ = false;
};

}  // namespace owl::media::playback

#endif  // PLAYERSESSION_STUB_H
