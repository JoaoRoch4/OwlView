// SPDX-License-Identifier: BSD-3-Clause
#ifndef LOGMODEL_H
#define LOGMODEL_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <atomic>

#include "appcommands.h"
#include "modalthread.h"

namespace owl::core::applog {
class RingFeed;
}  // namespace owl::core::applog

namespace owl::presentation::logwindow {

/**
 * The log window's lines (docs/superpowers/specs/2026-12-14-janela-de-log-
 * design.md, §5): the ring's, from when the model was made on, filtered by
 * how much they matter, by text and by category. New lines come from the
 * log's thread as a notice and are read here, on the GUI thread, in a
 * batch: a queued call per batch, not per line, so thousands of lines in a
 * second don't stall the list.
 */
class LogModel : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  /**
   * The levels shown, a bit per Level (1 << Debug …); every one at first.
   * Only the window: the log keeps its own level. One tab, a box per level
   * (the user, 2026-12-14: "Em vez de ser abas coloca uma só aba e chekbox
   * pra verbosidade").
   */
  Q_PROPERTY(int shownLevels READ shownLevels NOTIFY shownLevelsChanged FINAL)
  /** Shown lines hold this in their message or category, in any case. */
  Q_PROPERTY(QString textFilter READ textFilter WRITE setTextFilter NOTIFY
                 textFilterChanged FINAL)
  /**
   * Only this category's lines and those under it (a server's window:
   * "owl.bridge" takes in "owl.bridge.ibh.script"); "" for all.
   */
  Q_PROPERTY(QString categoryFilter READ categoryFilter WRITE setCategoryFilter
                 NOTIFY categoryFilterChanged FINAL)
  /** Whether the list is at its end, and so follows new lines. */
  Q_PROPERTY(bool following READ following WRITE setFollowing NOTIFY
                 followingChanged FINAL)
  /**
   * The window is up: off, no line is read and no row made; on again, what
   * the ring kept meanwhile comes at once.
   */
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
  /** The lines shown. */
  Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)
  /** What run() passes a line to; none answers "no commands". */
  Q_PROPERTY(owl::core::commands::AppCommands* commands READ commands WRITE
                 setCommands NOTIFY commandsChanged FINAL)

 public:
  /**
   * The most lines kept while reading back (not following): the ring's
   * size four times over, so a long read under a flood loses only the
   * oldest.
   */
  static constexpr int kHeldLines = 8000;
  /** How much a line matters, as the window's chips show it. */
  enum Level { Debug, Info, Warning, Error };
  Q_ENUM(Level)

  enum Role {
    SeqRole = Qt::UserRole + 1,
    TimeRole,
    LevelRole,
    CategoryRole,
    MessageRole,
  };

  /** The app's log (AppLog's ring). */
  explicit LogModel(QObject* parent = nullptr);
  /** Another ring's lines (the tests). */
  explicit LogModel(owl::core::applog::RingFeed* feed,
                    QObject* parent = nullptr);
  ~LogModel() override;

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  int shownLevels() const { return shown_levels_; }
  /**
   * Checks the levels from name up ("debug", "info", "warning", "error", as
   * Preferences::logLevel keeps it); "off" checks none; an unknown name
   * leaves them. The window opens this way from the saved level.
   */
  Q_INVOKABLE void showFrom(const QString& name);
  /**
   * The log's level the boxes make: the lowest checked level's name, or
   * "off" with none checked (the user, 2026-12-14: "tira aquela escolha nos
   * configs deixa só no modal").
   */
  Q_INVOKABLE QString keptLevel() const;
  /** Shows or hides a level's lines, on its own. */
  Q_INVOKABLE void setLevelShown(
      owl::presentation::logwindow::LogModel::Level level, bool shown);
  QString textFilter() const { return text_; }
  void setTextFilter(const QString& text);
  QString categoryFilter() const { return category_; }
  void setCategoryFilter(const QString& category);
  bool following() const { return following_; }
  void setFollowing(bool following);
  bool active() const { return active_; }
  void setActive(bool active);
  owl::core::commands::AppCommands* commands() const { return commands_; }
  void setCommands(owl::core::commands::AppCommands* commands);

  /** The lines shown, one per text line, for the clipboard. */
  Q_INVOKABLE QString copyShown() const;
  /** Hides the lines that came so far (the `clear` command). */
  Q_INVOKABLE void clear();
  /**
   * The whole run's log, with what Android kept of the app, as a file in the
   * phone's Download folder (logexport), written on the window's thread:
   * exported() or exportFailed() says how it went.
   */
  Q_INVOKABLE void exportLog();
  /** copyShown() on the clipboard (the window's Copy). */
  Q_INVOKABLE void copyToClipboard() const;
  /**
   * The command box's line, run by the commands, and kept for the arrows;
   * their answer.
   */
  Q_INVOKABLE QString run(const QString& line);
  /** The command before the one shown (the up arrow); the first stays. */
  Q_INVOKABLE QString previousCommand();
  /** The command after the one shown (the down arrow); "" past the newest. */
  Q_INVOKABLE QString nextCommand();

 signals:
  void shownLevelsChanged();
  void textFilterChanged();
  void categoryFilterChanged();
  void followingChanged();
  void countChanged();
  void commandsChanged();
  void activeChanged();
  /** The log is in path. */
  void exported(const QString& path);
  void exportFailed(const QString& reason);

 private:
  struct Line {
    qint64 seq = 0;
    QString time; /**< HH:mm:ss.zzz, made once: a delegate asks often. */
    Level level = Info;
    QString category;
    QString message;
  };

  /** Told of the ring's lines from here on, those it holds first. */
  void listen();
  /** On the log's thread: one queued read per batch. */
  void linesCame();
  /** On the GUI thread: reads the ring's new lines. */
  void pull();
  /** Drops the oldest lines past keep, and the rows they were. */
  void trimTo(qsizetype keep);
  bool shows(const Line& line) const;
  void rebuild();

  owl::core::applog::RingFeed* feed_;
  std::atomic<bool> pending_{false};
  /** One read per kPullMs at most: each insert lays out and draws again. */
  QTimer pull_timer_;
  qint64 seen_ = 0;    /**< The newest line read from the ring. */
  qint64 cleared_ = 0; /**< clear(): lines up to it stay hidden. */
  QList<Line> lines_;  /**< The ring's, as many as it keeps. */
  QList<Line> shown_;  /**< The rows: lines_ that pass the filters. */
  int shown_levels_ =
      (1 << Debug) | (1 << Info) | (1 << Warning) | (1 << Error);
  QString text_;
  QString category_;
  bool following_ = true;
  bool active_ = true;
  owl::core::ModalThread thread_{"log window"}; /**< While it is up. */
  QPointer<owl::core::commands::AppCommands> commands_;
  QStringList history_;      /**< This run's commands, oldest first. */
  qsizetype history_at_ = 0; /**< The one the arrows show; size() for none. */
};

}  // namespace owl::presentation::logwindow

#endif  // LOGMODEL_H
