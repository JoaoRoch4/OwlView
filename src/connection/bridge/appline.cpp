// SPDX-License-Identifier: BSD-3-Clause

#include "appline.h"

#include <QElapsedTimer>

namespace owl::connection::bridge {

bool AppLine::put(const std::shared_ptr<Question>& question) {
  const owl::core::MutexLocker lock(&mutex_);
  if (closed_) return false;
  question_ = question;
  if (serving_) {
    came_.wakeOne();
  } else {
    serving_ = true;
    QMetaObject::invokeMethod(
        app_, [line = shared_from_this()] { line->serve(); },
        Qt::QueuedConnection);
  }
  while (!question->answered && !closed_) answered_.wait(&mutex_);
  return question->answered;
}

void AppLine::serve() {
  QElapsedTimer spent;
  spent.start();
  while (const std::shared_ptr<Question> question = next()) {
    question->run();
    if (!finish(*question, spent.elapsed() < kSliceMs)) return;
  }
}

std::shared_ptr<AppLine::Question> AppLine::next() {
  const owl::core::MutexLocker lock(&mutex_);
  if (!question_ && !closed_) came_.wait(&mutex_, kLingerMs);
  if (!question_ || closed_) {
    serving_ = false;
    return nullptr;
  }
  return std::exchange(question_, nullptr);
}

bool AppLine::finish(Question& question, bool more) {
  const owl::core::MutexLocker lock(&mutex_);
  question.answered = true;
  answered_.wakeAll();
  // Under the lock, before the next question can come: it is posted anew.
  if (!more || closed_) serving_ = false;
  return serving_;
}

void AppLine::close() {
  const owl::core::MutexLocker lock(&mutex_);
  closed_ = true;
  question_ = nullptr;
  answered_.wakeAll();
}

bool AppLine::closed() const {
  const owl::core::MutexLocker lock(&mutex_);
  return closed_;
}

}  // namespace owl::connection::bridge
