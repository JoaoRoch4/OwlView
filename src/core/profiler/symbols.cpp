// SPDX-License-Identifier: BSD-3-Clause

#include "symbols.h"

#include <cxxabi.h>
#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <optional>
#include <span>
#include <utility>

namespace owl::core::profiler {

namespace {

std::string_view withoutFolder(std::string_view path) {
  return path.substr(path.rfind('/') + 1);
}

std::string_view folderOf(std::string_view path) {
  const std::size_t slash = path.rfind('/');
  return slash == std::string_view::npos ? std::string_view()
                                         : path.substr(0, slash + 1);
}

std::string demangled(const char* name) {
  int status = 0;
  const std::unique_ptr<char, decltype(&std::free)> text(
      abi::__cxa_demangle(name, nullptr, nullptr, &status), &std::free);
  return status == 0 && text ? std::string(text.get()) : std::string(name);
}

/** A file's bytes, mapped while this lives. */
class Mapped {
 public:
  explicit Mapped(const std::string& path) {
    const int file = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (file < 0) return;
    struct stat about{};
    if (fstat(file, &about) == 0 && about.st_size > 0) {
      const auto size = static_cast<std::size_t>(about.st_size);
      void* at = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, file, 0);
      if (at != MAP_FAILED) bytes_ = {static_cast<const std::byte*>(at), size};
    }
    close(file);
  }
  ~Mapped() {
    if (!bytes_.empty()) {
      munmap(const_cast<std::byte*>(bytes_.data()), bytes_.size());
    }
  }
  Mapped(const Mapped&) = delete;
  Mapped& operator=(const Mapped&) = delete;

  /** count things of T from offset on; none past the file's end. */
  template <typename T>
  std::span<const T> at(std::uint64_t offset, std::uint64_t count) const {
    if (offset > bytes_.size() ||
        count > (bytes_.size() - offset) / sizeof(T) ||
        offset % alignof(T) != 0) {
      return {};
    }
    return {std::bit_cast<const T*>(bytes_.data() + offset),
            static_cast<std::size_t>(count)};
  }

 private:
  std::span<const std::byte> bytes_;
};

}  // namespace

/** Code mapped from path, or from nowhere (`[anon:…]`). */
struct Symbols::Range {
  std::uintptr_t start = 0;
  std::uintptr_t end = 0;
  std::string path;
};

/** One loaded library: where its code is and, once asked, its functions. */
class Symbols::Library {
 public:
  Library(std::string path, std::uintptr_t base, Owner owner)
      : path_(std::move(path)), base_(base), owner_(owner) {}

  void addCode(std::uintptr_t start, std::uintptr_t size) {
    code_.emplace_back(start, start + size);
  }
  bool holds(std::uintptr_t address) const {
    return std::ranges::any_of(code_, [address](const auto& part) {
      return address >= part.first && address < part.second;
    });
  }

  Function at(std::uintptr_t address) {
    if (!file_) read();
    Function made{.name = std::string(withoutFolder(path_)),
                  .file = std::string(withoutFolder(path_)),
                  .owner = owner_,
                  .start = base_ == 0 ? 1 : base_,
                  .known = false};
    const std::uintptr_t inside = address - base_;
    auto after = std::ranges::upper_bound(functions_, inside, {}, &Entry::at);
    if (after == functions_.begin()) return made;
    const Entry& entry = *std::prev(after);
    // Past its end: a function the file has no name for.
    if (entry.size != 0 && inside >= entry.at + entry.size) return made;
    made.name = demangled(entry.name);
    made.start = base_ + entry.at;
    made.known = true;
    return made;
  }

 private:
  struct Entry {
    std::uintptr_t at = 0;
    std::uint64_t size = 0;
    const char* name = nullptr; /**< In file_. */
  };

  void read() {
    file_.emplace(path_);
    const auto head = file_->at<ElfW(Ehdr)>(0, 1);
    if (head.empty() || std::memcmp(head[0].e_ident, ELFMAG, SELFMAG) != 0 ||
        head[0].e_shentsize != sizeof(ElfW(Shdr))) {
      return;
    }
    const auto sections =
        file_->at<ElfW(Shdr)>(head[0].e_shoff, head[0].e_shnum);
    for (const auto& section : sections) {
      // The whole table, where the file kept it; the exported names always.
      if ((section.sh_type == SHT_SYMTAB || section.sh_type == SHT_DYNSYM) &&
          section.sh_link < sections.size()) {
        take(section, sections[section.sh_link]);
      }
    }
    std::ranges::stable_sort(functions_, {}, &Entry::at);
    const auto again = std::ranges::unique(functions_, {}, &Entry::at);
    functions_.erase(again.begin(), again.end());
  }

  void take(const ElfW(Shdr) & table, const ElfW(Shdr) & texts) {
    const auto names = file_->at<char>(texts.sh_offset, texts.sh_size);
    // Ends the last name: without it, one could run past the file.
    if (names.empty() || names.back() != '\0') return;
    for (const ElfW(Sym) & symbol : file_->at<ElfW(Sym)>(
             table.sh_offset, table.sh_size / sizeof(ElfW(Sym)))) {
      constexpr unsigned kType = 0xf;
      if ((symbol.st_info & kType) != STT_FUNC ||
          symbol.st_shndx == SHN_UNDEF || symbol.st_name >= names.size() ||
          names[symbol.st_name] == '\0') {
        continue;
      }
      functions_.push_back({.at = symbol.st_value,
                            .size = symbol.st_size,
                            .name = &names[symbol.st_name]});
    }
  }

  std::string path_;
  std::uintptr_t base_;
  Owner owner_;
  std::vector<std::pair<std::uintptr_t, std::uintptr_t>> code_;
  std::optional<Mapped> file_;
  std::vector<Entry> functions_;
};

Symbols::Symbols() {
  // Which library this code is in says what is the app's.
  struct Found {
    std::string path;
    std::uintptr_t base = 0;
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>> code;
    bool ours = false;
  };
  std::vector<Found> found;
  dl_iterate_phdr(
      [](dl_phdr_info* info, std::size_t, void* list) {
        Found library{.path = info->dlpi_name == nullptr ? "" : info->dlpi_name,
                      .base = info->dlpi_addr,
                      .code = {},
                      .ours = false};
        const auto here = std::bit_cast<std::uintptr_t>(&shortName);
        for (const auto& part : std::span(info->dlpi_phdr, info->dlpi_phnum)) {
          if (part.p_type != PT_LOAD || (part.p_flags & PF_X) == 0) continue;
          const std::uintptr_t start = library.base + part.p_vaddr;
          library.code.emplace_back(start, part.p_memsz);
          library.ours |= here >= start && here < start + part.p_memsz;
        }
        static_cast<std::vector<Found>*>(list)->push_back(std::move(library));
        return 0;
      },
      &found);
  for (Found& library : found) {
    if (library.path.empty()) {
      // The program itself has no name there.
      std::array<char, 4096> path{};
      const ssize_t length =
          library.ours ? readlink("/proc/self/exe", path.data(), path.size())
                       : -1;
      if (length > 0) {
        library.path.assign(path.data(), static_cast<std::size_t>(length));
      }
    }
    if (library.ours) app_folder_ = folderOf(library.path);
  }
  for (const Found& library : found) {
    const std::string_view file = withoutFolder(library.path);
    const Owner owner =
        library.ours ? Owner::kApp
        : file.contains("Qt6") || file.starts_with("libq") ||
                file.starts_with("libplugins_")
            ? Owner::kQt
        : !app_folder_.empty() && folderOf(library.path) == app_folder_
            ? Owner::kLibrary
            : Owner::kSystem;
    auto& made = libraries_.emplace_back(
        std::make_unique<Library>(library.path, library.base, owner));
    for (const auto& [start, size] : library.code) made->addCode(start, size);
  }

  // Code of no library: what ART compiled, and its boot images.
  std::ifstream maps("/proc/self/maps");
  for (std::string line; std::getline(maps, line);) {
    unsigned long long start = 0;
    unsigned long long end = 0;
    std::array<char, 5> rights{};
    int path = 0;
    if (std::sscanf(line.c_str(), "%llx-%llx %4s %*s %*s %*s %n", &start, &end,
                    rights.data(), &path) != 3 ||
        rights[2] != 'x') {
      continue;
    }
    others_.push_back({.start = static_cast<std::uintptr_t>(start),
                       .end = static_cast<std::uintptr_t>(end),
                       .path = line.substr(static_cast<std::size_t>(path))});
  }
}

Symbols::~Symbols() = default;

const Function& Symbols::at(std::uintptr_t address) {
  const auto known = found_.find(address);
  if (known != found_.end()) return known->second;
  return found_.emplace(address, find(address)).first->second;
}

Function Symbols::find(std::uintptr_t address) {
  for (const auto& library : libraries_) {
    if (library->holds(address)) return library->at(address);
  }
  constexpr std::array<std::string_view, 6> kArt{"dalvik", "jit",  ".oat",
                                                 ".odex",  ".art", ".vdex"};
  for (const Range& range : others_) {
    if (address < range.start || address >= range.end) continue;
    const bool java = std::ranges::any_of(kArt, [&range](std::string_view of) {
      return range.path.contains(of);
    });
    const std::string name =
        java ? "Kotlin or Java"
             : std::string(range.path.empty() ? "code without a file"
                                              : withoutFolder(range.path));
    return {.name = name,
            .file = std::string(withoutFolder(range.path)),
            .owner = java ? Owner::kJava : Owner::kSystem,
            .start = java ? 1 : range.start,
            .known = false};
  }
  return {.name = "?",
          .file = "",
          .owner = Owner::kSystem,
          .start = 0,
          .known = false};
}

std::string shortName(std::string_view name) {
  constexpr std::string_view kOperator = "operator";
  constexpr std::string_view kUnnamed = "(anonymous namespace)::";
  // The longest first: "<<=" is no "<<".
  constexpr auto kSigns = std::to_array<std::string_view>(
      {"<=>", "->*", "<<=", ">>=", "<<", ">>", "<=", ">=", "==", "!=",
       "&&",  "||",  "++",  "--",  "+=", "-=", "*=", "/=", "%=", "^=",
       "&=",  "|=",  "->",  "()",  "[]", "+",  "-",  "*",  "/",  "%",
       "^",   "&",   "|",   "~",   "!",  "=",  "<",  ">",  ","});
  std::string plain;
  std::size_t word = 0;  // Where the last word outside any bracket began.
  bool apart = false;    // A space came: what follows is another word.
  const auto add = [&plain, &word, &apart](std::string_view text) {
    if (std::exchange(apart, false)) word = plain.size();
    plain.append(text);
  };
  int angles = 0;
  int rounds = 0;
  std::size_t at = 0;
  while (at < name.size()) {
    const std::string_view rest = name.substr(at);
    const bool outside = angles == 0 && rounds == 0;
    if (outside && rest.starts_with(kUnnamed)) {
      at += kUnnamed.size();
      continue;
    }
    // An operator's signs are no brackets, and "operator bool" is one word.
    if (outside && rest.starts_with(kOperator)) {
      const std::string_view after = rest.substr(kOperator.size());
      const auto* sign = std::ranges::find_if(
          kSigns,
          [after](std::string_view of) { return after.starts_with(of); });
      const std::size_t length =
          kOperator.size() + (sign != kSigns.end()
                                  ? sign->size()
                                  : std::min(after.find('('), after.size()));
      add(rest.substr(0, length));
      at += length;
      continue;
    }
    ++at;
    switch (rest.front()) {
      case '<':
        ++angles;
        break;
      case '>':
        if (angles > 0) --angles;
        break;
      case '(':
        if (angles == 0) ++rounds;
        break;
      case ')':
        if (angles == 0 && rounds > 0) --rounds;
        break;
      case ' ':
        if (!outside) break;
        // After the parameters: " const", " [clone …]"; the name goes on only
        // in what a function holds, a lambda.
        if (name.substr(0, at - 1).ends_with(')')) {
          at = std::min(name.find("::", at), name.size());
        } else {
          apart = true;
        }
        break;
      default:
        if (outside) add(rest.substr(0, 1));
    }
  }
  // Before the last word: the type that a template returns.
  plain.erase(0, word);
  return plain.empty() ? std::string(name) : plain;
}

}  // namespace owl::core::profiler
