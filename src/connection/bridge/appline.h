// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPLINE_H
#define APPLINE_H

#include <QObject>
#include <QWaitCondition>
#include <memory>
#include <type_traits>
#include <utility>

#include "threadsafety.h"

namespace owl::connection::bridge {

/**
 * The server's thread asking the app, whose objects live on the GUI thread
 * (the user, 2026-12-23: "Faz esse server rodar na thread propria"). ask()
 * waits for the answer; the GUI thread never waits for the server's, and
 * close() lets a question go unanswered, so the two can't wait for each other
 * as the app ends.
 *
 * One page of the script asks up to two hundred things in a row. Once it
 * answers one, the GUI thread stays a moment for the next, so they take one
 * turn of its loop and not one each; it goes on with the screen after
 * kSliceMs at most.
 */
class AppLine : public std::enable_shared_from_this<AppLine> {
 public:
  /** How long the GUI thread waits for the next question. */
  static constexpr unsigned long kLingerMs = 1;
  /** The longest it answers before it goes on with the screen. */
  static constexpr qint64 kSliceMs = 8;

  /** Asks on app's thread; app outlives the server's. */
  explicit AppLine(QObject* app) : app_(app) {}

  /**
   * What question() gives on the app's thread. An empty value once closed.
   * It is copied there: what it captures must be its own. Never from the
   * app's thread.
   */
  template <typename F>
  auto ask(F question) -> std::invoke_result_t<F&> {
    using Answer = std::invoke_result_t<F&>;
    struct Asked final : Question {
      explicit Asked(F f) : question(std::move(f)) {}
      void run() override { answer = question(); }
      F question;
      Answer answer{};
    };
    const auto asked = std::make_shared<Asked>(std::move(question));
    // Unanswered, the app's thread may still be at it: its value stays there.
    return put(asked) ? std::move(asked->answer) : Answer{};
  }

  /** Has the app's thread run order, without waiting; not once closed. */
  template <typename F>
  void tell(F order) {
    QMetaObject::invokeMethod(
        app_,
        [line = shared_from_this(), order = std::move(order)] {
          if (!line->closed()) order();
        },
        Qt::QueuedConnection);
  }

  /** No more answers, those waited for included. On the app's thread. */
  void close() OWL_EXCLUDES(mutex_);

 private:
  struct Question {
    Question() = default;
    virtual ~Question() = default;
    Question(const Question&) = delete;
    Question& operator=(const Question&) = delete;
    virtual void run() = 0;
    bool answered = false; /**< Under mutex_. */
  };

  /** Waits for question's answer; false when there won't be one. */
  bool put(const std::shared_ptr<Question>& question) OWL_EXCLUDES(mutex_);
  /** On the app's thread: the question asked, and those that follow it. */
  void serve();
  /** The next question, waited for a moment; null when none came. */
  std::shared_ptr<Question> next() OWL_EXCLUDES(mutex_);
  /** question is answered; whether there is time for another. */
  bool finish(Question& question, bool more) OWL_EXCLUDES(mutex_);
  bool closed() const OWL_EXCLUDES(mutex_);

  QObject* const app_;
  mutable owl::core::Mutex mutex_{"the bridge's questions"};
  QWaitCondition came_;     /**< A question, for the app's thread. */
  QWaitCondition answered_; /**< An answer, or none any more. */
  std::shared_ptr<Question> question_ OWL_GUARDED_BY(mutex_);
  /** serve() runs, or is on its way. */
  bool serving_ OWL_GUARDED_BY(mutex_) = false;
  bool closed_ OWL_GUARDED_BY(mutex_) = false;
};

}  // namespace owl::connection::bridge

#endif  // APPLINE_H
