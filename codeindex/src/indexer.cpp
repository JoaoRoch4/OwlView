// SPDX-License-Identifier: BSD-3-Clause

#include "indexer.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <print>
#include <set>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "batch.h"
#include "batchqueue.h"
#include "compiledb.h"
#include "hashing.h"
#include "managedthread.h"
#include "memorybudget.h"
#include "metatypes.h"
#include "parser.h"
#include "records.h"
#include "store.h"

namespace codeindex {
namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;

constexpr std::string_view kAdvice =
    ": configure and build the app first (./buildApk.py, or native cmake "
    "--preset android && cmake --build --preset android -j 3)";

/** moc's metatypes of the app's own target (not the image plugins'). */
constexpr std::string_view kMetatypes =
    "meta_types/qt6mediaplayerapp_metatypes.json";

/** Set by SIGINT; the writer looks at it between batches. */
std::atomic<bool> interruptRequested{false};

void onInterrupt(int /*signal*/) { interruptRequested.store(true); }

/** SIGINT goes to onInterrupt while it lives. */
class InterruptGuard {
 public:
  InterruptGuard() {
    interruptRequested.store(false);
    previous_ = std::signal(SIGINT, onInterrupt);
  }
  InterruptGuard(const InterruptGuard&) = delete;
  InterruptGuard& operator=(const InterruptGuard&) = delete;
  ~InterruptGuard() { std::signal(SIGINT, previous_); }

 private:
  void (*previous_)(int) = nullptr;
};

std::int64_t unixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

/** The path relative to the root when it is under it, else absolute. */
std::string keyOf(const fs::path& file, const fs::path& root) {
  const fs::path relative = file.lexically_relative(root);
  if (!relative.empty() && *relative.begin() != "..") {
    return relative.generic_string();
  }
  return file.generic_string();
}

/** `git ls-files src`, relative to the root; empty outside a repository. */
std::vector<std::string> trackedFiles(const fs::path& root) {
  std::string quoted = "'";
  for (const char c : root.string()) {
    quoted += c == '\'' ? std::string("'\\''") : std::string(1, c);
  }
  quoted += '\'';
  const std::string command =
      "git -C " + quoted + " ls-files -- src 2>/dev/null";
  const std::unique_ptr<FILE, int (*)(FILE*)> pipe(popen(command.c_str(), "r"),
                                                   &pclose);
  std::vector<std::string> files;
  if (!pipe) {
    return files;
  }
  std::array<char, 4096> chunk{};
  std::string line;
  while (std::fgets(chunk.data(), chunk.size(), pipe.get()) != nullptr) {
    line += chunk.data();
    if (line.ends_with('\n')) {
      line.pop_back();
      files.push_back(std::move(line));
      line.clear();
    }
  }
  if (!line.empty()) {
    files.push_back(std::move(line));
  }
  return files;
}

/** Each path's hash (empty when it is gone), on `threads` threads. */
std::unordered_map<std::string, std::string> hashAll(
    const std::set<std::string>& paths, const fs::path& root, int threads) {
  const std::vector<std::string> list(paths.begin(), paths.end());
  std::vector<std::string> hashes(list.size());
  std::atomic<std::size_t> next{0};
  {
    std::vector<std::jthread> workers;
    const int count =
        std::clamp(static_cast<int>(list.size()), 1, std::max(1, threads));
    workers.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
      workers.emplace_back([&] {
        for (std::size_t j = next++; j < list.size(); j = next++) {
          hashes[j] = hashFile(root / list[j]);
        }
      });
    }
  }
  std::unordered_map<std::string, std::string> byPath;
  byPath.reserve(list.size());
  for (std::size_t i = 0; i < list.size(); ++i) {
    byPath.emplace(list[i], std::move(hashes[i]));
  }
  return byPath;
}

/** What changed since the last run. */
struct Change {
  std::unordered_set<std::string> dirty; /**< Changed, new or removed. */
  std::unordered_set<std::string> known; /**< In the database already. */

  /**
   * Whether a parse of `tu` hands over the rows of `file`: the unit's own
   * always, and the files that changed or that the database lacks.
   */
  [[nodiscard]] bool emits(const std::string& tu,
                           const std::string& file) const {
    return file == tu || dirty.contains(file) || !known.contains(file);
  }
};

/** The readers' threads; LIFO in the MemoryManagement joins them first. */
struct ReaderPool {
  std::vector<std::unique_ptr<ManagedThread>> threads;
};

/**
 * What the readers share: the queue of units, the next index, and how many
 * parse now. It outlives their threads (runIndex joins them first).
 */
class Readers {
 public:
  Readers(const fs::path& root, const std::vector<const Unit*>& queue,
          const Change& change, BatchQueue& batches)
      : root_(root), queue_(queue), change_(change), batches_(batches) {}

  /** One unit: waits for memory, parses, hands the batch to the writer. */
  void iterate(const std::stop_token& stop, ManagedThread& self) {
    std::size_t index = 0;
    {
      std::unique_lock lock(mutex_);
      // Another parse only while the memory has room for one, or when no
      // other reader is parsing.
      while (!stop.stop_requested() && working_ > 0 &&
             !roomForAnother(availableKb())) {
        idle_.wait_for(lock, stop, 500ms, [this] { return working_ == 0; });
      }
      if (stop.stop_requested()) {
        return;
      }
      index = next_++;
      if (index >= queue_.size()) {
        ++finished_;
        self.request_stop();
        return;
      }
      ++working_;
    }
    const Working working(*this);
    const Unit& unit = *queue_[index];
    self.set_status("unit", unit.file);
    const Unit adjusted{.file = unit.file,
                        .absolute = unit.absolute,
                        .args = adjustArgs(unit.args)};
    Batch batch =
        parseUnit(adjusted, root_, [this, &unit](const std::string& file) {
          return change_.emits(unit.file, file);
        });
    // A parse that ends after the stop is dropped: its unit is read again
    // by the next run.
    if (!stop.stop_requested()) {
      batches_.push(std::move(batch), stop);
    }
  }

  /** Readers that found the queue empty, after their last batch went. */
  [[nodiscard]] int finished() const { return finished_.load(); }

 private:
  /** Counts one parse while it lives. */
  class Working {
   public:
    explicit Working(Readers& readers) : readers_(readers) {}
    Working(const Working&) = delete;
    Working& operator=(const Working&) = delete;
    ~Working() {
      {
        const std::lock_guard lock(readers_.mutex_);
        --readers_.working_;
      }
      readers_.idle_.notify_all();
    }

   private:
    Readers& readers_;
  };

  const fs::path& root_;
  const std::vector<const Unit*>& queue_;
  const Change& change_;
  BatchQueue& batches_;
  std::mutex mutex_;
  std::condition_variable_any idle_;
  std::size_t next_ = 0;
  int working_ = 0;
  std::atomic<int> finished_{0};
};

/** The one writer: a transaction per batch, each file from one unit only. */
class Writer {
 public:
  Writer(Store& store, const Change& change,
         std::unordered_map<std::string, std::string>& hashes,
         const fs::path& root, IndexReport& report, std::size_t total)
      : store_(store),
        change_(change),
        hashes_(hashes),
        root_(root),
        report_(report),
        total_(total) {}

  /**
   * Writes the batch's files that no other batch of this run wrote: each is
   * forgotten, then gets this batch's rows, its FileRow and, for the unit,
   * its includes. Another batch's rows for a file already written are
   * dropped, so a header's rows land once.
   */
  void write(const Batch& batch) {
    std::map<std::string, Rows> rows;
    for (const auto& row : batch.symbols) {
      rows[row.file].symbols.push_back(&row);
    }
    for (const auto& row : batch.definitions) {
      rows[row.file].definitions.push_back(&row);
    }
    for (const auto& row : batch.relations) {
      rows[row.file].relations.push_back(&row);
    }
    // Every file the parse spoke for, rows or not: a header with none still
    // gets its FileRow, or it would look new to every run.
    std::set<std::string> files{batch.tu};
    for (const auto& header : batch.includes) {
      if (change_.emits(batch.tu, header)) {
        files.insert(header);
      }
    }
    for (const auto& [file, unused] : rows) {
      files.insert(file);
    }
    const std::int64_t now = unixNow();
    store_.begin();
    try {
      for (const auto& file : files) {
        if (!claimed_.insert(file).second) {
          continue;
        }
        store_.forgetFile(file);
        if (const auto found = rows.find(file); found != rows.end()) {
          put(found->second);
        }
        const bool unit = file == batch.tu;
        store_.put(FileRow{.path = file,
                           .hash = hashOf(file),
                           .kind = unit ? "source" : "header",
                           .parse_ms = unit ? batch.parse_ms : 0,
                           .indexed_at = now});
        if (unit) {
          for (const auto& header : batch.includes) {
            store_.put(IncludeRow{.tu = file, .header = header});
          }
        }
      }
      store_.commit();
    } catch (...) {
      store_.rollback();
      throw;
    }
    report_.errors.insert(report_.errors.end(), batch.errors.begin(),
                          batch.errors.end());
    ++report_.reparsed;
    std::println(stderr, "[{}/{}] {} {:.1f} s", report_.reparsed, total_,
                 batch.tu, static_cast<double>(batch.parse_ms) / 1000.0);
  }

  /** The files a batch of this run wrote. */
  [[nodiscard]] const std::set<std::string>& claimed() const {
    return claimed_;
  }

 private:
  struct Rows {
    std::vector<const SymbolRow*> symbols;
    std::vector<const DefinitionRow*> definitions;
    std::vector<const RelationRow*> relations;
  };

  void put(const Rows& rows) {
    for (const SymbolRow* row : rows.symbols) {
      store_.put(*row);
    }
    for (const DefinitionRow* row : rows.definitions) {
      store_.put(*row);
    }
    for (const RelationRow* row : rows.relations) {
      store_.put(*row);
    }
    report_.symbols += static_cast<int>(rows.symbols.size());
  }

  /** The hash taken at the start, or now for a header no one knew. */
  const std::string& hashOf(const std::string& file) {
    auto found = hashes_.find(file);
    if (found == hashes_.end()) {
      found = hashes_.emplace(file, hashFile(root_ / file)).first;
    }
    return found->second;
  }

  Store& store_;
  const Change& change_;
  std::unordered_map<std::string, std::string>& hashes_;
  const fs::path& root_;
  IndexReport& report_;
  std::size_t total_;
  std::set<std::string> claimed_;
};

/**
 * moc's metatypes, read again as a whole when their hash changed (or with
 * `full`): the Qt types and members, and the file's own row.
 */
void indexMetatypes(Store& store, const IndexOptions& options,
                    const std::vector<FileRow>& stored, IndexReport& report) {
  const fs::path file = options.build / kMetatypes;
  const std::string key = keyOf(file, options.root);
  const std::string hash = hashFile(file);
  if (hash.empty()) {
    report.warnings.push_back("no " + file.string() +
                              ": the Qt types are left out");
    if (!stored.empty()) {
      store.forgetQt();
      for (const auto& row : stored) {
        store.forgetFile(row.path);
      }
    }
    return;
  }
  if (!options.full && stored.size() == 1 && stored.front().path == key &&
      stored.front().hash == hash) {
    return;
  }
  QtRows rows;
  try {
    rows = readMetatypes(file, options.root);
  } catch (const std::exception& error) {
    report.errors.emplace_back(error.what());
    return;
  }
  store.forgetQt();
  for (const auto& row : stored) {
    store.forgetFile(row.path);
  }
  for (const auto& row : rows.types) {
    store.put(row);
  }
  for (const auto& row : rows.members) {
    store.put(row);
  }
  store.put(FileRow{.path = key,
                    .hash = hash,
                    .kind = "metatypes",
                    .parse_ms = 0,
                    .indexed_at = unixNow()});
}

/** Joins the readers, then lets the batch queue go, however runIndex ends. */
class ReleaseReaders {
 public:
  explicit ReleaseReaders(MemoryManagement& memory) : memory_(memory) {}
  ReleaseReaders(const ReleaseReaders&) = delete;
  ReleaseReaders& operator=(const ReleaseReaders&) = delete;
  ~ReleaseReaders() {
    memory_.Release<ReaderPool>();
    memory_.Release<BatchQueue>();
  }

 private:
  MemoryManagement& memory_;
};

}  // namespace

void requireBuild(const fs::path& build) {
  for (const fs::path& needed :
       {build / "clangd" / "compile_commands.json",
        build / "MediaPlayerApp_autogen" / "include"}) {
    if (!fs::exists(needed)) {
      throw MissingBuild("no " + needed.string() + std::string(kAdvice));
    }
  }
}

IndexReport runIndex(const IndexOptions& options, MemoryManagement& memory) {
  const auto start = std::chrono::steady_clock::now();
  requireBuild(options.build);
  auto* const store = memory.Get<Store>();
  if (store == nullptr) {
    throw std::logic_error("runIndex: the MemoryManagement holds no Store");
  }
  const InterruptGuard interrupt;
  IndexReport report;

  const fs::path compileCommands =
      options.build / "clangd" / "compile_commands.json";
  const std::vector<Unit> units = loadUnits(compileCommands, options.root);
  report.units = static_cast<int>(units.size());
  report.warnings = staleness(units, compileCommands, options.root,
                              trackedFiles(options.root));

  // What the database knows: the files (moc's metatypes apart) and each
  // unit's headers.
  std::unordered_map<std::string, FileRow> known;
  std::vector<FileRow> metatypes;
  for (auto& row : store->files()) {
    if (row.kind == "metatypes") {
      metatypes.push_back(std::move(row));
    } else {
      std::string path = row.path;
      known.emplace(std::move(path), std::move(row));
    }
  }
  std::unordered_map<std::string, std::vector<std::string>> headersOf;
  for (auto& row : store->includes()) {
    headersOf[row.tu].push_back(std::move(row.header));
  }

  // The hashes, in parallel: the units, their known headers, every file.
  std::set<std::string> paths;
  std::unordered_set<std::string> unitFiles;
  for (const auto& unit : units) {
    paths.insert(unit.file);
    unitFiles.insert(unit.file);
  }
  for (const auto& [tu, headers] : headersOf) {
    paths.insert(headers.begin(), headers.end());
  }
  for (const auto& [path, row] : known) {
    paths.insert(path);
  }
  auto hashes = hashAll(paths, options.root, options.jobs);

  // The dirty files: changed, new, or removed (gone from the disk, or a
  // unit no longer in the compile database).
  Change change;
  for (const auto& [path, row] : known) {
    change.known.insert(path);
    const std::string& hash = hashes[path];
    if (hash.empty() || (row.kind == "source" && !unitFiles.contains(path))) {
      report.removed.push_back(path);
      change.dirty.insert(path);
    } else if (options.full || hash != row.hash) {
      change.dirty.insert(path);
    }
  }
  std::ranges::sort(report.removed);
  for (const auto& unit : units) {
    if (!known.contains(unit.file)) {
      change.dirty.insert(unit.file);
    }
  }

  // The queue: a unit is read again when it, or a header it includes,
  // changed, or when the database has never had it as a unit; the slowest
  // first (the ones never timed in front), then by path.
  std::vector<const Unit*> queue;
  for (const auto& unit : units) {
    const auto row = known.find(unit.file);
    bool reread = options.full || row == known.end() ||
                  row->second.kind != "source" ||
                  change.dirty.contains(unit.file);
    if (!reread) {
      if (const auto headers = headersOf.find(unit.file);
          headers != headersOf.end()) {
        reread = std::ranges::any_of(headers->second,
                                     [&](const std::string& header) {
                                       return change.dirty.contains(header);
                                     });
      }
    }
    if (reread) {
      queue.push_back(&unit);
    }
  }
  report.skipped = report.units - static_cast<int>(queue.size());
  const auto timeOf = [&](const Unit* unit) {
    const auto row = known.find(unit->file);
    return row == known.end() || row->second.parse_ms <= 0
               ? std::numeric_limits<std::int64_t>::max()
               : row->second.parse_ms;
  };
  std::ranges::sort(queue, [&](const Unit* a, const Unit* b) {
    const std::int64_t ta = timeOf(a);
    const std::int64_t tb = timeOf(b);
    return ta != tb ? ta > tb : a->file < b->file;
  });

  const int readers = readersFor(options.jobs, availableKb());
  report.jobs = readers;
  Writer writer(*store, change, hashes, options.root, report, queue.size());
  std::stop_source stop;
  {
    auto& batches = memory.Push<BatchQueue>(
        "batches", 2 * static_cast<std::size_t>(readers));
    Readers shared(options.root, queue, change, batches);
    const ReleaseReaders release(memory);
    auto& pool = memory.Push<ReaderPool>("readers");
    for (int i = 0; i < readers && !queue.empty(); ++i) {
      pool.threads.push_back(std::make_unique<ManagedThread>(
          ManagedThread::Config{std::format("reader{}", i)},
          [&shared](const std::stop_token& token, ManagedThread& self) {
            shared.iterate(token, self);
          },
          stop.get_token()));
    }
    const int started = static_cast<int>(pool.threads.size());

    // The writer: each batch as it comes. After SIGINT, the ones already
    // queued are written and the readers stop.
    while (true) {
      if (!report.interrupted && interruptRequested.load()) {
        report.interrupted = true;
        stop.request_stop();
      }
      if (auto batch = batches.pop(report.interrupted ? 0ms : 100ms)) {
        writer.write(*batch);
        continue;
      }
      if (report.interrupted) {
        break;
      }
      if (shared.finished() == started) {
        // Every reader pushed its last batch before it finished.
        while (auto batch = batches.pop(0ms)) {
          writer.write(*batch);
        }
        break;
      }
    }
    for (const auto& thread : pool.threads) {
      const auto errors = thread->errors();
      report.errors.insert(report.errors.end(), errors.begin(), errors.end());
    }
  }

  // What no batch wrote: the removed files and, after a whole run, the
  // dirty files no unit spoke for, the headers no unit includes any more,
  // and moc's metatypes.
  store->begin();
  try {
    if (report.interrupted) {
      for (const auto& path : report.removed) {
        store->forgetFile(path);
      }
    } else {
      for (const auto& path : change.dirty) {
        if (!writer.claimed().contains(path)) {
          store->forgetFile(path);
        }
      }
      std::unordered_set<std::string> included;
      for (auto& row : store->includes()) {
        included.insert(std::move(row.header));
      }
      for (const auto& row : store->files()) {
        if (row.kind == "header" && !included.contains(row.path)) {
          store->forgetFile(row.path);
        }
      }
      indexMetatypes(*store, options, metatypes, report);
    }
    store->commit();
  } catch (...) {
    store->rollback();
    throw;
  }
  // The text search is rebuilt even after SIGINT: an external-content
  // table left stale gives wrong rowids.
  store->finish();
  report.seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
          .count();
  return report;
}

}  // namespace codeindex
