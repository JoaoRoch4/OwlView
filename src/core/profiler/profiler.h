// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_CORE_PROFILER_PROFILER_H
#define OWL_CORE_PROFILER_PROFILER_H

#include <owl/async/worker.h>
#include <qqmlregistration.h>

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <memory>

#include "calltree.h"

namespace owl::core::profiler {

/** A block of the flame graph, for QML: its place as parts of the width. */
struct FlameBlock {
  Q_GADGET
  QML_VALUE_TYPE(flameBlock)
  Q_PROPERTY(int node MEMBER node FINAL)
  Q_PROPERTY(int depth MEMBER depth FINAL)
  Q_PROPERTY(qreal left MEMBER left FINAL)
  Q_PROPERTY(qreal width MEMBER width FINAL)
  Q_PROPERTY(QString label MEMBER label FINAL)
  /** Whose code it is: the graph's colours, 0 the app, 1 Qt, 2 a library. */
  Q_PROPERTY(int owner MEMBER owner FINAL)
  /** A caller of the block the graph is of. */
  Q_PROPERTY(bool above MEMBER above FINAL)

 public:
  int node = 0;
  int depth = 0;
  qreal left = 0;
  qreal width = 0;
  QString label;
  int owner = 0;
  bool above = false;
  bool operator==(const FlameBlock&) const = default;
};

/**
 * The debuggable apps' own profiler, for the window (ProfilerWindow.qml) and
 * the commands: record() samples every thread for some seconds and makes the
 * flame graph; look() takes every thread's call stack at once. The work is on
 * a thread of its own, so the app is used as ever meanwhile.
 */
class Profiler : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  /** Whether this build has it: the debuggable ones. */
  Q_PROPERTY(bool available READ available CONSTANT FINAL)
  Q_PROPERTY(State state READ state NOTIFY stateChanged FINAL)
  /** The seconds a recording still has. */
  Q_PROPERTY(int left READ left NOTIFY leftChanged FINAL)
  /** What there is to show: the last thing asked for. */
  Q_PROPERTY(View view READ view NOTIFY viewChanged FINAL)
  /** What the last recording was: how long, and how much processor. */
  Q_PROPERTY(QString summary READ summary NOTIFY viewChanged FINAL)
  Q_PROPERTY(QStringList stacks READ stacks NOTIFY viewChanged FINAL)
  /** The graph of focus, without what is narrower than least. */
  Q_PROPERTY(QList<owl::core::profiler::FlameBlock> blocks READ blocks NOTIFY
                 blocksChanged FINAL)
  /** How many rows it has. */
  Q_PROPERTY(int rows READ rows NOTIFY blocksChanged FINAL)
  /** The narrowest block worth a place, as a part of the width. */
  Q_PROPERTY(qreal least READ least WRITE setLeast NOTIFY blocksChanged FINAL)
  /** The block the graph is of; 0, the whole. */
  Q_PROPERTY(int focus READ focus WRITE setFocus NOTIFY blocksChanged FINAL)
  /** The focused function, whole, its file, and what it took. */
  Q_PROPERTY(QString focusName READ focusName NOTIFY blocksChanged FINAL)
  Q_PROPERTY(QString focusFile READ focusFile NOTIFY blocksChanged FINAL)
  Q_PROPERTY(QString focusTime READ focusTime NOTIFY blocksChanged FINAL)

 public:
  enum State { Idle, Recording, Reading };
  Q_ENUM(State)
  enum View { Nothing, Graph, Stacks };
  Q_ENUM(View)

  static constexpr int kSeconds = 10;
  static constexpr int kLongest = 60;

  explicit Profiler(QObject* parent = nullptr);
  ~Profiler() override;

  /** The one QML has; null before a screen asked for it. */
  static Profiler* instance();

  static bool available();
  State state() const { return state_; }
  int left() const { return left_; }
  View view() const { return view_; }
  QString summary() const { return summary_; }
  QStringList stacks() const { return stacks_; }
  QList<owl::core::profiler::FlameBlock> blocks() const { return blocks_; }
  int rows() const { return rows_; }
  qreal least() const { return least_; }
  void setLeast(qreal least);
  int focus() const { return focus_; }
  void setFocus(int node);
  QString focusName() const;
  QString focusFile() const;
  QString focusTime() const;

  /**
   * Samples every thread for seconds (1 to kLongest), then makes the graph:
   * recorded(). False while it is at something already.
   */
  Q_INVOKABLE bool record(int seconds);
  /** Ends the recording now, with what there is. */
  Q_INVOKABLE void stop();
  /** Every thread's call stack, now. */
  Q_INVOKABLE bool look();
  /** What is shown, in a file of the Download folder. */
  Q_INVOKABLE void save();
  /** Asks for the window (UiMain's), from the settings. */
  Q_INVOKABLE void openWindow() { emit windowAsked(); }

  /** The functions that took the most themselves, a line each. */
  QString hottest(int count) const;
  /** Every stack of the recording, a line each (CallTree::folded()). */
  QString folded() const;

 signals:
  void stateChanged();
  void leftChanged();
  void viewChanged();
  void blocksChanged();
  void windowAsked();
  void recorded();
  void saved(const QString& path);
  void saveFailed(const QString& reason);

 private:
  /** What a recording became. */
  struct Made {
    std::shared_ptr<const CallTree> tree;
    std::chrono::milliseconds length{0};
    std::size_t lost = 0;
  };

  Made make(int seconds);
  void take(const Made& made);
  void setState(State state);
  void setView(View view);
  void setLeft(int left);
  void lay();
  /** Samples as time, and as a part of the recording. */
  QString amount(std::size_t samples) const;

  State state_ = Idle;
  View view_ = Nothing;
  int left_ = 0;
  QElapsedTimer since_;
  int seconds_ = 0;
  QTimer clock_;
  std::shared_ptr<const CallTree> tree_;
  QString summary_;
  QStringList stacks_;
  QList<FlameBlock> blocks_;
  int rows_ = 0;
  qreal least_ = 0.01;
  int focus_ = 0;
  std::atomic<bool> enough_{false};
  /** Last: it ends before what its work touches. */
  owl::async::Worker worker_{"profiler"};
};

}  // namespace owl::core::profiler

#endif  // OWL_CORE_PROFILER_PROFILER_H
