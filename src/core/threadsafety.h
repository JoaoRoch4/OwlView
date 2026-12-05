// SPDX-License-Identifier: BSD-3-Clause

#ifndef THREADSAFETY_H
#define THREADSAFETY_H

#include <QMutex>
#include <QtGlobal>

/**
 * @file
 * Clang's thread-safety analysis (the user, 2026-12-04: "analisa e aplica
 * os atributos"): a member declared OWL_GUARDED_BY(mutex_) and touched
 * without that owl::core::Mutex held, through an owl::core::MutexLocker, is a
 * compile error (-Werror=thread-safety, cmake/threadsafety.cmake). The macros
 * are clang's attributes, empty for another compiler and for moc, which
 * reads the members of a Q_OBJECT class.
 */

#if defined(__clang__) && !defined(Q_MOC_RUN)
#define OWL_THREAD_ATTRIBUTE(x) __attribute__((x))
#else
#define OWL_THREAD_ATTRIBUTE(x)
#endif

/** A type that is a lock (owl::core::Mutex). */
#define OWL_CAPABILITY(x) OWL_THREAD_ATTRIBUTE(capability(x))
/** A type that holds a lock for its lifetime (owl::core::MutexLocker). */
#define OWL_SCOPED_CAPABILITY OWL_THREAD_ATTRIBUTE(scoped_lockable)
/** A member or global read and written only with lock x held. */
#define OWL_GUARDED_BY(x) OWL_THREAD_ATTRIBUTE(guarded_by(x))
/** A pointer whose pointee is read and written only with lock x held. */
#define OWL_PT_GUARDED_BY(x) OWL_THREAD_ATTRIBUTE(pt_guarded_by(x))
/** A function its caller calls with these locks held. */
#define OWL_REQUIRES(...) OWL_THREAD_ATTRIBUTE(requires_capability(__VA_ARGS__))
/** A function that takes these locks itself: its caller must not hold them. */
#define OWL_EXCLUDES(...) OWL_THREAD_ATTRIBUTE(locks_excluded(__VA_ARGS__))
/** A function that returns with these locks (or this) held. */
#define OWL_ACQUIRE(...) OWL_THREAD_ATTRIBUTE(acquire_capability(__VA_ARGS__))
/** A function that returns with these locks (or this) released. */
#define OWL_RELEASE(...) OWL_THREAD_ATTRIBUTE(release_capability(__VA_ARGS__))
/** A function the analysis skips: say why next to it. */
#define OWL_NO_THREAD_SAFETY_ANALYSIS \
  OWL_THREAD_ATTRIBUTE(no_thread_safety_analysis)

namespace owl::core {

/**
 * A QMutex the analysis knows as a lock. A QMutex itself to Qt: a
 * QWaitCondition waits on it as before (wake_.wait(&mutex_)).
 */
class OWL_CAPABILITY("mutex") Mutex : public QMutex {
 public:
  /** Locks it, as QMutex::lock(). */
  void lock() noexcept OWL_ACQUIRE() { QMutex::lock(); }
  /** Unlocks it, as QMutex::unlock(). */
  void unlock() noexcept OWL_RELEASE() { QMutex::unlock(); }
};

/**
 * Holds a Mutex from its construction to its end, as QMutexLocker, which the
 * analysis doesn't know: with a QMutexLocker, a guarded member reads as
 * unlocked.
 */
class OWL_SCOPED_CAPABILITY MutexLocker {
 public:
  /** Locks mutex until this goes out of scope. */
  explicit MutexLocker(Mutex* mutex) OWL_ACQUIRE(mutex) : mutex_(mutex) {
    mutex->lock();
  }
  ~MutexLocker() OWL_RELEASE() { mutex_->unlock(); }
  Q_DISABLE_COPY_MOVE(MutexLocker)

 private:
  Mutex* mutex_; /**< The lock held. */
};

}  // namespace owl::core

#endif  // THREADSAFETY_H
