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
  Q_INVOKABLE void keepPlace(const QUrl& source, qint64 position_ms) {
    places_.insert(source, position_ms);
    emit placeKept(source, position_ms);
  }
  /**
   * Where source's thumbnail player starts: where the last rub on it left
   * it, -1 for none (from the start). Kept while the app runs.
   */
  Q_INVOKABLE qint64 placeOf(const QUrl& source) const {
    return places_.value(source, -1);
  }

 signals:
  void sourceChanged();
  void frameChanged();
  void mainPlayingChanged();
  void placeKept(const QUrl& source, qint64 position_ms);

 private:
  void grab(const QUrl& source, const QList<int>& missing, int generation);
  void show(int scene);
  void tick();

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
  QHash<QUrl, qint64> places_;    /**< keepPlace's, by video, in ms. */
};

}  // namespace owl::media::thumbs

#endif  // SCENEPREVIEW_H
