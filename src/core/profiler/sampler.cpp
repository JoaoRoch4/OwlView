// SPDX-License-Identifier: BSD-3-Clause

#include "sampler.h"

#include <dirent.h>
#include <sys/syscall.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cerrno>
#include <charconv>
#include <csignal>
#include <fstream>
#include <mutex>
#include <string_view>
#include <thread>
#include <utility>

namespace owl::core::profiler {

namespace {

/** A profiler's own signal: nothing in Android or Qt uses it. */
constexpr int kSignal = SIGPROF;
/**
 * A sample's words before its frames: the link register, and before it the
 * thread in 32 bits, whether it is cut in one, its weight in 15 and the
 * frames' count in 16.
 */
constexpr std::size_t kHead = 2;
constexpr std::uint64_t kCut = 1ULL << 31;
constexpr int kWeightAt = 16;
constexpr int kHeaviest = 1000;
constexpr std::uint64_t kCount = 0xffff;
/** A frame further from the last than this is no frame. */
constexpr std::uintptr_t kFarthest = std::uintptr_t{1} << 20;
constexpr std::uintptr_t kPage = 4096;
/** How long stacks() waits for the answers. */
constexpr std::chrono::milliseconds kAnswer{400};

/** The return address without arm64's signature in its upper bits. */
std::uintptr_t withoutSignature(std::uintptr_t address) {
#if defined(__aarch64__)
  // xpaclri, which only knows x30; a processor without signatures skips it.
  register std::uintptr_t link asm("x30") = address;
  asm("hint #7" : "+r"(link));
  return link;
#else
  return address;
#endif
}

/** Where the signal found the thread. */
struct Place {
  std::uintptr_t at = 0;
  std::uintptr_t frame = 0; /**< The frame pointer. */
  std::uintptr_t stack = 0; /**< The stack pointer. */
  std::uintptr_t link = 0;
};

Place placeOf(const ucontext_t& context) {
#if defined(__aarch64__)
  const auto& at = context.uc_mcontext;
  return {.at = at.pc,
          .frame = at.regs[29],
          .stack = at.sp,
          .link = withoutSignature(at.regs[30])};
#elif defined(__x86_64__)
  const auto& at = context.uc_mcontext.gregs;
  return {.at = static_cast<std::uintptr_t>(at[REG_RIP]),
          .frame = static_cast<std::uintptr_t>(at[REG_RBP]),
          .stack = static_cast<std::uintptr_t>(at[REG_RSP]),
          .link = 0};
#else
#error "The profiler reads arm64's and x86_64's registers only"
#endif
}

/**
 * Whether the page of address can be read, asked of the kernel: a stack that
 * another language wrote may lead anywhere, and a handler must not crash. The
 * kernel reads the new mask before it finds that the first argument means
 * nothing, so only the errno differs (abseil and gperftools ask the same way).
 */
bool readable(std::uintptr_t address) {
  constexpr int kNoSuchHow = ~0;
  constexpr std::size_t kMaskSize = 8;
  errno = 0;
  syscall(SYS_rt_sigprocmask, kNoSuchHow, address & ~std::uintptr_t{7}, nullptr,
          kMaskSize);
  return errno != EFAULT;
}

/** gettid(), which old C libraries have no function for. */
int thisThread() { return static_cast<int>(syscall(SYS_gettid)); }

/** Every thread's id, from /proc. */
std::vector<int> threadIds() {
  std::vector<int> ids;
  DIR* folder = opendir("/proc/self/task");
  if (folder == nullptr) return ids;
  while (const dirent* entry = readdir(folder)) {
    const std::string_view name(entry->d_name);
    int id = 0;
    const auto read =
        std::from_chars(name.data(), name.data() + name.size(), id);
    if (read.ec == std::errc() && read.ptr == name.data() + name.size()) {
      ids.push_back(id);
    }
  }
  closedir(folder);
  std::ranges::sort(ids);
  return ids;
}

/** A thread's name as the system has it; empty once it is gone. */
std::string nameOf(int thread) {
  std::ifstream file("/proc/self/task/" + std::to_string(thread) + "/comm");
  std::string name;
  std::getline(file, name);
  return name;
}

}  // namespace

/**
 * Where the handler writes: one block taken before anything is sampled, and a
 * count that says how much is in use. Nothing in it waits for a lock or asks
 * for memory, which a signal's handler may not.
 */
class Sampler::Room {
 public:
  explicit Room(std::size_t words) : words_(words) {}

  /** The one the handler writes to; null: none. */
  static void use(Room* room) {
    install();
    active_.store(room);
    if (room != nullptr) return;
    // One may still be writing into the room that was.
    while (writing_.load() != 0) std::this_thread::yield();
  }

  /** Every sample, once nothing writes here any more. */
  std::vector<Sample> samples() const {
    std::vector<Sample> read;
    const std::size_t end = std::min(used_.load(), words_.size());
    std::size_t at = 0;
    while (at + kHead <= end) {
      const std::uint64_t head = words_[at];
      const std::size_t count = head & kCount;
      // Reserved past the end by one that then gave up.
      if (count == 0 || at + kHead + count > end) break;
      const auto first =
          words_.begin() + static_cast<std::ptrdiff_t>(at + kHead);
      read.push_back(
          {.thread = static_cast<int>(head >> 32),
           .frames = {first, first + static_cast<std::ptrdiff_t>(count)},
           .link = words_[at + 1],
           .cut = (head & kCut) != 0,
           .weight = static_cast<int>((head & (kCut - 1)) >> kWeightAt)});
      at += kHead + count;
    }
    return read;
  }
  std::size_t lost() const { return lost_.load(); }
  std::size_t taken() const { return taken_.load(); }

 private:
  /**
   * Once and for good: a signal still on its way when a recording ends would
   * otherwise find no handler, and that ends the app.
   */
  static void install() {
    static std::once_flag once;
    std::call_once(once, [] {
      struct sigaction action{};
      action.sa_sigaction = &Room::onSignal;
      // SA_RESTART: a wait goes on after it. SA_ONSTACK: a thread with a
      // stack for signals (each of Android's has one) needs no room of its
      // own.
      action.sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK;
      sigfillset(&action.sa_mask);
      sigaction(kSignal, &action, nullptr);
    });
  }

  static void onSignal(int /*signal*/, siginfo_t* info, void* context) {
    const int error = errno;
    writing_.fetch_add(1);
    if (Room* room = active_.load()) {
      const int missed = info->si_code == SI_TIMER ? info->si_overrun : 0;
      room->take(*static_cast<const ucontext_t*>(context),
                 1 + std::clamp(missed, 0, kHeaviest));
    }
    writing_.fetch_sub(1);
    errno = error;
  }

  void take(const ucontext_t& context, int weight) {
    const Place place = placeOf(context);
    std::array<std::uintptr_t, kDepth> frames;
    std::size_t count = 0;
    frames[count++] = place.at;
    // A frame starts with its caller's frame and the address to go back to,
    // on arm64 and on x86_64 alike, and each caller's is further up.
    std::uintptr_t frame = place.frame;
    std::uintptr_t below = place.stack;
    std::uintptr_t good_page = 0;
    bool cut = false;
    while (frame % sizeof(frame) == 0 && frame >= below &&
           frame - below < kFarthest) {
      const std::uintptr_t back = frame + sizeof(frame);
      if (back / kPage != good_page) {
        if (!readable(frame) || !readable(back)) break;
        good_page = back / kPage;
      }
      const std::uintptr_t caller =
          withoutSignature(*std::bit_cast<const std::uintptr_t*>(back));
      if (caller < kPage) break;
      if (count == frames.size()) {
        cut = true;
        break;
      }
      frames[count++] = caller;
      below = frame + 1;
      frame = *std::bit_cast<const std::uintptr_t*>(frame);
    }

    const std::size_t at = used_.fetch_add(kHead + count);
    if (at + kHead + count > words_.size()) {
      lost_.fetch_add(1);
      return;
    }
    words_[at] = (static_cast<std::uint64_t>(thisThread()) << 32) |
                 (cut ? kCut : 0) |
                 (static_cast<std::uint64_t>(weight) << kWeightAt) | count;
    words_[at + 1] = place.link;
    std::copy_n(frames.begin(), count,
                words_.begin() + static_cast<std::ptrdiff_t>(at + kHead));
    taken_.fetch_add(1);
  }

  static constinit std::atomic<Room*> active_;
  static constinit std::atomic<int> writing_;

  std::vector<std::uint64_t> words_;
  std::atomic<std::size_t> used_{0};
  std::atomic<std::size_t> taken_{0};
  std::atomic<std::size_t> lost_{0};
};

constinit std::atomic<Sampler::Room*> Sampler::Room::active_{nullptr};
constinit std::atomic<int> Sampler::Room::writing_{0};

/** A timer per thread, on the processor time of that thread. */
class Sampler::Timers {
 public:
  explicit Timers(int rate) : interval_(1'000'000'000L / rate) {}
  ~Timers() {
    for (const auto& [thread, timer] : timers_) timer_delete(timer);
  }
  Timers(const Timers&) = delete;
  Timers& operator=(const Timers&) = delete;

  bool has(int thread) const { return timers_.contains(thread); }

  bool add(int thread) {
    // The kernel's own number for a thread's clock: what
    // pthread_getcpuclockid() answers, which wants a pthread_t.
    constexpr clockid_t kThreadsTime = 6;
    const clockid_t clock =
        static_cast<clockid_t>(~static_cast<unsigned>(thread) << 3) |
        kThreadsTime;
    sigevent event{};
    event.sigev_notify = SIGEV_THREAD_ID;
    event.sigev_signo = kSignal;
#if defined(sigev_notify_thread_id)
    event.sigev_notify_thread_id = thread;
#else
    event._sigev_un._tid = thread;
#endif
    timer_t timer{};
    if (timer_create(clock, &event, &timer) != 0) return false;
    const itimerspec every{.it_interval = {.tv_sec = 0, .tv_nsec = interval_},
                           .it_value = {.tv_sec = 0, .tv_nsec = interval_}};
    if (timer_settime(timer, 0, &every, nullptr) != 0) {
      timer_delete(timer);
      return false;
    }
    timers_.emplace(thread, timer);
    return true;
  }

 private:
  long interval_;
  std::map<int, timer_t> timers_;
};

Sampler::Sampler() = default;

Sampler::~Sampler() {
  if (room_) stop();
}

bool Sampler::start(int rate) {
  // 8 MB: some 30,000 samples of a deep stack, all threads together.
  constexpr std::size_t kWords = std::size_t{1} << 20;
  if (room_) return false;
  room_ = std::make_unique<Room>(kWords);
  timers_ = std::make_unique<Timers>(rate);
  names_.clear();
  began_ = std::chrono::steady_clock::now();
  Room::use(room_.get());
  look();
  return !names_.empty();
}

void Sampler::look() {
  if (!timers_) return;
  const int self = thisThread();
  for (const int thread : threadIds()) {
    if (thread == self) continue;
    if (timers_->has(thread) || timers_->add(thread)) {
      // Again each time: a thread takes its name after it starts.
      if (std::string name = nameOf(thread); !name.empty()) {
        names_[thread] = std::move(name);
      }
    }
  }
}

Recording Sampler::stop() {
  Recording made;
  if (!room_) return made;
  look();
  timers_.reset();
  Room::use(nullptr);
  made.samples = room_->samples();
  made.lost = room_->lost();
  made.threads = std::move(names_);
  made.length = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now() - began_);
  room_.reset();
  return made;
}

Recording Sampler::stacks() { return ask(threadIds()); }

Recording Sampler::stackOf(int thread) { return ask({thread}); }

Recording Sampler::ask(const std::vector<int>& threads) {
  constexpr std::size_t kWordsEach = kHead + kDepth;
  Recording made;
  Room room(threads.size() * kWordsEach);
  Room::use(&room);
  std::size_t asked = 0;
  for (const int thread : threads) {
    made.threads[thread] = nameOf(thread);
    if (syscall(SYS_tgkill, getpid(), thread, kSignal) == 0) ++asked;
  }
  const auto until = std::chrono::steady_clock::now() + kAnswer;
  while (room.taken() < asked && std::chrono::steady_clock::now() < until) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  Room::use(nullptr);
  made.samples = room.samples();
  return made;
}

}  // namespace owl::core::profiler
