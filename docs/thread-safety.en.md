# Clang's thread-safety analysis

[Português](thread-safety.md) · **English**

The user's request of 2026-12-04: "depois analisa e aplica os atributos". At compile time, clang checks that data shared between threads is only touched with its mutex locked. A locking mistake becomes a build error, and not a rare crash on the phone.

**Since 2026-12-22 the mutex is owl-stl's:** `owl::core::Mutex` is `owl::async::mutex<QThread>` (an annotated `QMutex`), `MutexLocker` is `owl::async::lock`, and every shared mutex has a name. Whoever waits for one shows in the log and in the `threads` command as `waiting for <name>`. The threads: `docs/threads.md`.

## How it works

- **`src/core/threadsafety.h`**: the `OWL_*` macros (clang's attributes; empty on another compiler and for moc), `owl::core::Mutex` and `owl::core::MutexLocker`.
  - `Mutex` is a `QMutex` annotated as a *capability*. It inherits from `QMutex`, and that is why `QWaitCondition::wait(&mutex_)` still accepts it.
  - `MutexLocker` is the `QMutexLocker` that the analysis sees (*scoped capability*). With a `QMutexLocker`, which is not annotated, the guarded member shows up as unlocked.
- **`cmake/threadsafety.cmake`**: turns on `-Wthread-safety -Werror=thread-safety` in clang. It applies to `MediaPlayerApp` and to every target in `tests/`. The group includes `-Wthread-safety-attributes`, which catches a misplaced annotation that clang would otherwise ignore silently. The cloud Tests build with clang 23, so every push checks the analysis.
  - **The proof that it acts, and not just that the flags are there:** on the first configure, two test compilations. Reading a guarded member with the lock held must compile, and the same read without the lock must fail; if either one does the opposite, the configure stops. After that, every configure prints `-- Thread-safety analysis: on, as errors (…)`. Ninja doesn't show the command lines, and this is the line to look for in a run's log.
- **How to annotate:**
  - The mutex becomes `owl::core::Mutex` (`mutable` if it already was).
  - Each member it guards gets `OWL_GUARDED_BY(mutex_)`, after the name and before the initializer: `bool quit_ OWL_GUARDED_BY(mutex_) = false;`.
  - Each `QMutexLocker` on it becomes `owl::core::MutexLocker`.
  - A function that expects the mutex already locked takes `OWL_REQUIRES(mutex_)`.
  - A function that must not be called with it locked takes `OWL_EXCLUDES(mutex_)`.
- **`guarded_by` only works on members and on global variables.** On a function-local `static`, clang rejects it. That is why the mutex and the data go together into a `struct` in an anonymous namespace, returned by a function with a `static` inside. These are the `Store` of `tagapi.cpp` and the `KnownKinds` of `mediakind.cpp` (the `Store` of the old `debuglog.cpp` went away with it on 2026-12-14, when the log moved to `owl::core::applog`).
- **What stays out:**
  - a `std::atomic` read without a lock (`ThumbService`'s `compress_`);
  - what only one thread touches;
  - what is written once before the thread is born.

## Where it already is (the `clang-attributes` branch, on top of `owl-namespaces` 0.0.20, now in `main`)

- `connection/gallery/tagapi.cpp`: the `Store` (the API address that a test swaps, read by the worker threads).
- `media/formats/mediakind.cpp`: the per-extension kind cache of `mediaKindOf()`, which used to be two local `static`s.
- `android/jnicall.h`: `[[nodiscard]]` on `callInt()`, whose result is the reason for the call. `call()` goes without it: a Java `void` method (`startActivity`) returns an empty `QJniObject`, which nobody reads.

## What's left, to apply after each category's namespace batch

The annotations change the same lines that the namespace batch rewrites, which qualifies the members' types. That is why each file is annotated after its batch, in a commit of its own.

| File | Mutex | What it guards | Watch out |
|---|---|---|---|
| `connection/gallery/boardlogins.h` | `mutex_` (`mutable`) | `logins_` | `state_` stays out |
| `connection/gallery/gallerydl.cpp` | `mutex` (anonymous-namespace global) | `cancelled`, `pids` (outside Android) | both are globals: `OWL_GUARDED_BY(mutex)` works directly |
| `connection/web/ytdlp.cpp` | `cancel_mutex` (global) | `cancelled` | — |
| `connection/web/ytdlp.cpp` | `prepare()`'s `mutex` (local `static`) | `prepared` (local `static`) | goes into a `struct`, like `KnownKinds` |
| `jobs/downloadmanager.h` | `mutex_` (`mutable`) + `wake_` | `queue_`, `running_`, `cancelled_`, `paused_`, `busy_works_`, `quit_`, `leftovers_gone_`, `folders_` | `wake_.wait(&mutex_)` at `downloadmanager.cpp:797` and `:809` |
| `jobs/reducemanager.h` | `mutex_` + `wake_` | `queue_`, `running_`, `stop_`, `quit_` | `wake_.wait` at `reducemanager.cpp:552`; `thread_` stays out |
| `library/database/mediadb.h` | `mutex_` (`mutable`) | `db_` (the `sqlite3*`) | `OWL_PT_GUARDED_BY(mutex_)` if the pointer only changes in `open`/the destructor, otherwise `OWL_GUARDED_BY` |
| `library/database/mediaindex.h` | `mutex_` (`mutable`) + `wake_` | `media_`, `pending_`, `walking_`, `scanning_`, `quit_` | `wake_.wait` at `mediaindex.cpp:106` |
| `media/thumbs/seekpreview.h` | `mutex_` + `wake_` | `wanted_source_`, `wanted_ms_`, `release_`, `quit_` | `wake_.wait` at `seekpreview.cpp:101` |
| `media/thumbs/thumbservice.h` | `mutex_` (`mutable`) + `wake_` | `facts_`, `remote_`, `used_`, `jobs_`, `order_`, `probes_`, `probing_`, `borrowed_`, `quit_`, `making_`, `making_since_` | `compress_` is atomic, and `thread_` and `readers_` stay out; 22 locks in the `.cpp` |

**`core/logfile.cpp` stays out.** It uses `std::mutex`, `std::condition_variable` and a `std::unique_lock` unlocked in the middle (`lock.unlock()`). Android's libc++ only annotates `std::mutex` with `_LIBCPP_ENABLE_THREAD_SAFETY_ANNOTATIONS`, the cloud Tests' libstdc++ never annotates it, and `unique_lock` is not annotated in either. To join the analysis, it would need to move to `owl::core::Mutex` with `QWaitCondition` and a locker that can unlock, which would be a change in behavior, not an annotation.

**`lifetimebound`** (`[[clang::lifetimebound]]`, which warns when a returned reference outlives the object it came from): no function in `src/` returns a reference or a view into a parameter, so there is nowhere to put it. Checked on 2026-12-04: the ones that return a reference or a view (`pair()` in `colors.h`, `of()` in `textvalues.h`, `folderKey()` in `downloadmanager.cpp`) take an enum or a `bool` and return static data.
