// SPDX-License-Identifier: BSD-3-Clause

#ifndef STREAMFETCH_H
#define STREAMFETCH_H

#include <owl/async/thread.h>

#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QIODevice>
#include <QString>
#include <QTemporaryFile>
#include <QUrl>
#include <QWaitCondition>
#include <QtTypes>
#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <stop_token>
#include <thread>

#include "byteranges.h"
#include "threadsafety.h"

namespace owl::connection::web {

class StreamFetch;

/**
 * A video on the web as the player reads it (StreamDevice): one file
 * (StreamFetch), or its picture and its sound apart (StreamPair).
 */
class StreamSource {
 public:
  /** How it goes, for the bar and for holding the play (BufferGate). */
  struct Look {
    qint64 size = -1;     /**< The video's; -1 while unknown. */
    qint64 ahead_to = 0;  /**< Where the bytes that came without a gap end. */
    double speed = 0;     /**< Bytes per second, lately. */
    bool whole = false;   /**< Every byte came. */
    bool refused = false; /**< It can't be brought this way: play the link. */
    bool failed = false;  /**< It gave up midway. */
  };

  StreamSource() = default;
  virtual ~StreamSource() = default;
  StreamSource(const StreamSource&) = delete;
  StreamSource& operator=(const StreamSource&) = delete;

  [[nodiscard]] virtual const QUrl& url() const = 0;
  /**
   * The file with the picture; null when it is this one, which who asks
   * holds already.
   */
  [[nodiscard]] virtual std::shared_ptr<StreamFetch> picture() const {
    return nullptr;
  }
  /** The bytes there from at on, and the rest. */
  [[nodiscard]] virtual Look look(qint64 at) const = 0;
  /** Waits until the size is known: false when it can't be brought. */
  virtual bool ready(const std::atomic<bool>& gone) = 0;
  /**
   * Up to most bytes at at, waiting for the first of them; -1 when they won't
   * come, or once gone turned true (wake()).
   */
  virtual qint64 read(qint64 at, char* to, qint64 most,
                      const std::atomic<bool>& gone) = 0;
  /** Who waits looks again: at its gone, for one. */
  virtual void wake() = 0;
};

/**
 * A video on the web, brought whole to a temporary file while it plays (the
 * user, 2026-12-24: "o player online, ele não dá buffer, ele fica travando.
 * Então, faz um sistema que ele espera um pouco para ter buffer, até ele ter
 * o vídeo inteiro"). Qt reads 4 seconds ahead at most, so any dip of the
 * network stopped the picture.
 *
 * One thread asks the server for pieces (an HTTP Range each), from where the
 * reader is to the end, then what was left behind it. A reader kept waiting
 * somewhere else (a seek, an MP4's index at the end of the file) has the
 * thread go there at once. A connection that drops is tried again. The file
 * has no name on the disk, so it goes with the app however that ends.
 *
 * What can't be brought this way says so before it is read (ready() false): a
 * playlist of pieces (HLS, DASH), a server that takes no Range, no room.
 */
class StreamFetch : public StreamSource {
 public:
  struct Options {
    /** After the first failure; it doubles, up to 8 times. */
    std::chrono::milliseconds retry{1000};
    /** Failures in a row, once the video began to come, until it gives up. */
    int tries = 8;
    /** Left free on the disk, at least. */
    qint64 spare = qint64{512} * 1024 * 1024;
  };
  explicit StreamFetch(const QUrl& url);
  StreamFetch(const QUrl& url, const Options& options);
  /** Asks the thread to stop and waits: off the GUI thread (an Errand). */
  ~StreamFetch() override;

  [[nodiscard]] const QUrl& url() const override { return url_; }
  [[nodiscard]] Look look(qint64 at) const override OWL_EXCLUDES(mutex_);
  bool ready(const std::atomic<bool>& gone) override OWL_EXCLUDES(mutex_);
  qint64 read(qint64 at, char* to, qint64 most,
              const std::atomic<bool>& gone) override
      OWL_EXCLUDES(mutex_, read_mutex_);
  /** What is there already of at's most bytes, without waiting; 0: nothing. */
  qint64 peek(qint64 at, char* to, qint64 most)
      OWL_EXCLUDES(mutex_, read_mutex_);
  /** Bytes another connection brought (StreamSide). */
  bool put(qint64 at, const QByteArray& bytes)
      OWL_EXCLUDES(mutex_, read_mutex_);
  /** Where the piece missing at at ends, at most most further on. */
  [[nodiscard]] qint64 missingTo(qint64 at, qint64 most) const
      OWL_EXCLUDES(mutex_);
  void wake() override OWL_EXCLUDES(mutex_);

 private:
  struct Request; /**< One request's state, for libcurl's callbacks. */

  void run(const std::stop_token& stop);
  /** What to ask for next; none when all came. */
  std::optional<ByteRanges::Range> next() const OWL_REQUIRES(mutex_);
  /** Whether the reader waits for bytes the one at at won't bring soon. */
  bool wantedElsewhere(qint64 at) const OWL_REQUIRES(mutex_);
  /** The first answer's head: the size, the file; false when it can't be. */
  bool begin(const Request& request) OWL_EXCLUDES(mutex_, read_mutex_);
  /** data came for at; false: stop this request. */
  bool take(Request& request, const char* data, qint64 length)
      OWL_EXCLUDES(mutex_);
  void count(qint64 bytes) OWL_REQUIRES(mutex_);

  const QUrl url_;
  const Options options_;
  mutable owl::core::Mutex mutex_{"a video from the web"};
  mutable QWaitCondition changed_;
  ByteRanges came_ OWL_GUARDED_BY(mutex_);
  Look look_ OWL_GUARDED_BY(mutex_);
  qint64 reader_ OWL_GUARDED_BY(mutex_) = 0;    /**< Where it reads next. */
  bool waiting_ OWL_GUARDED_BY(mutex_) = false; /**< For reader_'s byte. */
  /** The speed's window: what came since it opened. */
  QElapsedTimer window_ OWL_GUARDED_BY(mutex_);
  qint64 window_bytes_ OWL_GUARDED_BY(mutex_) = 0;
  QTemporaryFile file_; /**< The thread's, to write. */
  owl::core::Mutex read_mutex_{"a video's file"};
  QFile reading_ OWL_GUARDED_BY(read_mutex_);
  owl::async::thread<std::jthread> thread_; /**< Last: it uses the rest. */
};

/**
 * A StreamSource as the file QMediaPlayer reads (setSourceDevice). open(),
 * read() and seek() are FFmpeg's threads'; they wait for the bytes. hangUp()
 * ends every wait: before the player is given something else, as it waits for
 * those threads.
 */
class StreamDevice : public QIODevice {
  Q_OBJECT

 public:
  explicit StreamDevice(std::shared_ptr<StreamSource> stream,
                        QObject* parent = nullptr);

  void hangUp();
  bool open(OpenMode mode) override;
  [[nodiscard]] qint64 size() const override { return size_; }

 protected:
  qint64 readData(char* data, qint64 most) override;
  qint64 writeData(const char* data, qint64 most) override;

 private:
  std::shared_ptr<StreamSource> stream_;
  std::atomic<bool> gone_ = false;
  std::atomic<qint64> size_ = 0;
};

/**
 * A second reader of the same video, for a few bytes far from where it plays
 * (the seek bar's frames): what came already is read at once, the rest over a
 * connection of its own, so the video's keeps coming. What it brings stays for
 * the player too. One thread reads; any may hangUp().
 */
class StreamSide {
 public:
  explicit StreamSide(std::shared_ptr<StreamFetch> fetch);
  ~StreamSide();
  StreamSide(const StreamSide&) = delete;
  StreamSide& operator=(const StreamSide&) = delete;

  [[nodiscard]] qint64 size() const { return fetch_->look(0).size; }
  /** Up to most bytes at at; 0 at the end, -1 when they can't be had. */
  qint64 read(qint64 at, char* to, qint64 most);
  /** The read under way, and any after, end. */
  void hangUp() { gone_ = true; }

 private:
  struct Easy; /**< libcurl's handle. */

  std::shared_ptr<StreamFetch> fetch_;
  std::unique_ptr<Easy> easy_;
  std::atomic<bool> gone_ = false;
};

}  // namespace owl::connection::web

#endif  // STREAMFETCH_H
