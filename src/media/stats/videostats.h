// SPDX-License-Identifier: BSD-3-Clause

#ifndef VIDEOSTATS_H
#define VIDEOSTATS_H

#include <qqmlregistration.h>

#include <QList>
#include <QMediaPlayer>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QSize>
#include <QString>
#include <QTimer>
#include <memory>
#include <optional>

#include "framestats.h"
#include "gputimer.h"
#include "inforows.h"
#include "modalthread.h"
#include "usage.h"

namespace owl::media::stats {

/**
 * The live statistics over the video (StatsPanel.qml; the user, 2026-12-24:
 * "igual as estatísticas para nerd do YouTube, só que também com informações
 * do celular"), once a second while active: what the video is and how its
 * frames reach the screen, and what the phone and the app are doing.
 *
 * What the system has to be asked is read on the panel's own thread
 * (ModalThread, as every modal: "Lembrando que esse modal tem que rodar na
 * thread dos modais"), which starts as the panel opens and ends as it closes;
 * the GUI thread only words the answer. Not active, nothing is measured.
 */
class VideoStats : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QMediaPlayer* player READ player WRITE setPlayer NOTIFY
                 playerChanged FINAL)
  Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY
                 windowChanged FINAL)
  /** The panel is on show: measured from here on, from zero. */
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
  /** What decodes the video, as MediaInfo words it. */
  Q_PROPERTY(
      QString decoder READ decoder WRITE setDecoder NOTIFY decoderChanged FINAL)
  /** The video's lines, and the phone's. */
  Q_PROPERTY(QList<owl::presentation::ui::InfoRow> video READ video NOTIFY
                 changed FINAL)
  Q_PROPERTY(QList<owl::presentation::ui::InfoRow> phone READ phone NOTIFY
                 changed FINAL)
  /** What the graph's bars and its line are. */
  Q_PROPERTY(QString graphNote READ graphNote NOTIFY changed FINAL)

 public:
  /** What the video's lines say. */
  struct Video {
    QSize size;
    double fps = 0; /**< The file's own rate; 0 when unknown. */
    QString codec;
    QString decoder;
    bool playing = false;
    FrameStats::Counts frames;
    double refresh_hz = 0;
    double rate = 1; /**< How fast it plays: 2 while held. */
  };
  /** What the phone's lines say. */
  struct Phone {
    QString processor;         /**< The cores' names (processor::names()). */
    std::optional<double> cpu; /**< The app's share of it, 0 to 1. */
    Usage usage;
    QString gpu;
    std::optional<double> gpu_ms; /**< Each frame's time on it. */
  };

  explicit VideoStats(QObject* parent = nullptr);
  ~VideoStats() override;

  QMediaPlayer* player() const { return player_; }
  void setPlayer(QMediaPlayer* player);
  QQuickWindow* window() const { return window_; }
  void setWindow(QQuickWindow* window);
  bool active() const { return active_; }
  void setActive(bool active);
  QString decoder() const { return decoder_; }
  void setDecoder(const QString& decoder);
  QList<owl::presentation::ui::InfoRow> video() const { return video_; }
  QList<owl::presentation::ui::InfoRow> phone() const { return phone_; }
  QString graphNote() const { return graph_note_; }

  /** The frames' times, for the graph's own thread (FrameGraph). */
  std::shared_ptr<const FrameStats> frames() const { return frames_; }

  /** The lines, worded; one with nothing to say is left out. */
  static QList<owl::presentation::ui::InfoRow> videoRows(const Video& video);
  static QList<owl::presentation::ui::InfoRow> phoneRows(const Phone& phone);

 signals:
  void playerChanged();
  void windowChanged();
  void activeChanged();
  void decoderChanged();
  void changed();

 private:
  /** What the panel's thread brings back. */
  struct Reading {
    QString processor; /**< The first time only. */
    Usage usage;
  };

  /** Connects to the player and the window, or lets go of them. */
  void watch();
  void watchSink();
  /** The screen's, in Hz; 0 when unknown. */
  double refreshRate() const;
  /** What plays, and how long each frame should stay. */
  void follow();
  /** Has the panel's thread read the phone, unless it still is. */
  void ask();
  void take(int generation, const Reading& reading);
  void word();

  QPointer<QMediaPlayer> player_;
  QPointer<QQuickWindow> window_;
  QPointer<GpuTimer> gpu_; /**< The window's child. */
  bool active_ = false;
  QString decoder_;
  QList<owl::presentation::ui::InfoRow> video_;
  QList<owl::presentation::ui::InfoRow> phone_;
  QString graph_note_;

  /** FFmpeg's thread and the render thread hold it too. */
  std::shared_ptr<FrameStats> frames_ = std::make_shared<FrameStats>();
  QList<QMetaObject::Connection> watched_;
  QMetaObject::Connection sink_connection_;
  QTimer timer_;
  owl::core::ModalThread thread_{"statistics"}; /**< While active. */
  int generation_ = 0; /**< This opening's; an older one's answer is stale. */
  bool asked_ = false;
  Phone now_;
};

}  // namespace owl::media::stats

#endif  // VIDEOSTATS_H
