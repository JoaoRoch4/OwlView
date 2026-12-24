// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCENEPREVIEW_H
#define SCENEPREVIEW_H

#include <qqmlregistration.h>

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <atomic>

#include "holdplaces.h"
#include "liftedframes.h"

namespace owl::media::thumbs {

/**
 * The Image Board Helper's "hold for a slideshow" scene preview, for a video's
 * thumbnail: while a finger holds it, its scenes from 00:00 through the video
 * (0%, 10% … 90%) in a loop, each for 0.2 s once there. The scenes are key
 * frames grabbed once in the background (FrameGrabber, Android only) and kept
 * next to the thumbnails; one still missing after 1 s is skipped for the next.
 * QML shows frame over the held thumbnail, with position and time. Or, with
 * Preferences' Play while the main video doesn't play, the video itself
 * (playing).
 */
class ScenePreview : public QObject {
  Q_OBJECT
  QML_ELEMENT
  /** The video being previewed; empty when none. */
  Q_PROPERTY(QUrl source READ source NOTIFY sourceChanged FINAL)
  /** The scene on show (a JPEG file); empty until the first is ready. */
  Q_PROPERTY(QUrl frame READ frame NOTIFY frameChanged FINAL)
  /** Its place in the video, from 0 to 1. */
  Q_PROPERTY(qreal position READ position NOTIFY frameChanged FINAL)
  /** "01:23 / 04:56". */
  Q_PROPERTY(QString time READ time NOTIFY frameChanged FINAL)
  /**
   * The preview plays the video itself (Preferences::holdPreview, Play):
   * QML puts a muted player over the thumbnail, decoded by MediaCodec and
   * drawn straight from its texture (OpenGL ES), instead of the scenes.
   */
  Q_PROPERTY(bool playing READ playing NOTIFY sourceChanged FINAL)
  /**
   * The previewed video's frame rate (ThumbService's facts), for the
   * screen's rate while it plays (ScreenRate); 0 when unknown.
   */
  Q_PROPERTY(double fps READ fps NOTIFY sourceChanged FINAL)
  /**
   * Main.qml's: whether the main video plays (then a hold shows the scenes,
   * leaving the hardware decoder to it).
   */
  Q_PROPERTY(bool mainPlaying READ mainPlaying WRITE setMainPlaying NOTIFY
                 mainPlayingChanged FINAL)

  /** Bumped when a placeOf() changed. */
  Q_PROPERTY(int places READ places NOTIFY placesChanged FINAL)

 public:
  explicit ScenePreview(QObject* parent = nullptr);
  ~ScenePreview() override;

  QUrl source() const { return source_; }
  QUrl frame() const;
  qreal position() const;
  QString time() const;
  bool playing() const { return playing_; }
  double fps() const;
  bool mainPlaying() const { return main_playing_; }
  void setMainPlaying(bool playing);

  /**
   * Starts the slideshow of source's scenes (videos only; nothing for others).
   */
  Q_INVOKABLE void start(const QUrl& source);
  /** The finger lifted: the thumbnail comes back. */
  Q_INVOKABLE void stop();
  /**
   * A rub on source's thumbnail left it at position_ms: placeKept, for
   * the player to start there (PlayerSession::startNextAt, in Main.qml),
   * and the thumbnail's own player goes on from there when held again
   * (placeOf; the user, 2026-11-23: "o próprio player na miniatura tem que
   * parar ali também e continuar dali").
   */
  Q_INVOKABLE void keepPlace(const QUrl& source, qint64 position_ms);
  /**
   * The finger lifted off source's thumbnail while it played, at
   * position_ms: the thumbnail's player goes on from there when held again;
   * the video itself, tapped, starts as always.
   */
  Q_INVOKABLE void liftedAt(const QUrl& source, qint64 position_ms);
  /**
   * stop(), once what picture shows (the playing video's item) is kept as the
   * lifted one's, when it has a place to go on from: call liftedAt() or
   * keepPlace() before.
   */
  Q_INVOKABLE void stopOn(QQuickItem* picture);
  /**
   * What source's video showed when the finger lifted, as long as its place
   * is kept; empty for none. A binding reads places with it.
   */
  Q_INVOKABLE QUrl liftedFrame(const QUrl& source) const;
  /** source's thumbnail plays from the start again. */
  Q_INVOKABLE void forgetPlace(const QUrl& source);
  /**
   * Where source's thumbnail player starts: where the last hold left it, for
   * a minute (HoldPlaces); -1 for none (from the start). A binding reads
   * places with it, to be told of a change.
   */
  Q_INVOKABLE qint64 placeOf(const QUrl& source) const;
  int places() const { return places_changed_; }

 signals:
  void sourceChanged();
  void frameChanged();
  void mainPlayingChanged();
  void placeKept(const QUrl& source, qint64 position_ms);
  void placesChanged();

 private:
  void grab(const QUrl& source, const QList<int>& missing, int generation);
  void show(int scene);
  void tick();
  /** A place came or went: who shows one looks, and again in a minute. */
  void notePlaces();

  QThreadPool pool_; /**< One grab at a time; a stopped one ends early. */
  QTimer timer_;
  QElapsedTimer clock_; /**< Since the scene on show (or the start) appeared. */
  /** Bumped by start() and stop(): a grab for an older one stops. */
  std::atomic<int> generation_ = 0;
  bool borrowed_ = false; /**< ThumbService's decoder, while a preview runs. */
  bool playing_ = false;
  bool main_playing_ = false;
  QUrl source_;
  QList<bool> ready_; /**< By scene. */
  int shown_ = -1;    /**< The scene on show; -1 for none yet. */
  int next_ = 0;      /**< The scene due after it. */
  qint64 duration_ms_ = -1;
  QHash<QUrl, qint64> durations_; /**< Of the videos held before, in ms. */
  HoldPlaces places_;
  int places_changed_ = 0;
  QTimer places_timer_; /**< A place's minute, up. */
  LiftedFrames lifted_;
};

}  // namespace owl::media::thumbs

#endif  // SCENEPREVIEW_H
