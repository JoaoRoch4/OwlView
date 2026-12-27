// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_CORE_PROFILER_SYMBOLS_H
#define OWL_CORE_PROFILER_SYMBOLS_H

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace owl::core::profiler {

/** Whose code a function is, for its colour in the graph. */
enum class Owner : std::uint8_t {
  kApp,     /**< The app's own. */
  kQt,      /**< Qt's. */
  kLibrary, /**< Another library that comes in the app (FFmpeg…). */
  kSystem,  /**< Android's, or the desktop's. */
  kJava,    /**< Kotlin and Java, whose functions have no names here. */
};

/** The function at an address. */
struct Function {
  std::string name; /**< With its parameters; the file's name if unknown. */
  std::string file; /**< The library's, without its folder. */
  Owner owner = Owner::kSystem;
  /** Where it starts: the same for each address in it. */
  std::uintptr_t start = 0;
  bool known = false; /**< Whether it has a name of its own. */
};

/**
 * Names addresses of this process, from the symbols in its libraries' files:
 * the debuggable APKs keep theirs. It reads whole files the first time an
 * address falls in one, so never on the GUI thread. The libraries are those
 * loaded when it is made.
 */
class Symbols {
 public:
  Symbols();
  ~Symbols();
  Symbols(const Symbols&) = delete;
  Symbols& operator=(const Symbols&) = delete;

  /** The function that holds address; its caller must outlive no use of it. */
  const Function& at(std::uintptr_t address);

 private:
  class Library;
  struct Range;

  Function find(std::uintptr_t address);

  std::vector<std::unique_ptr<Library>> libraries_;
  std::vector<Range> others_; /**< Mapped code of no library: ART's. */
  std::unordered_map<std::uintptr_t, Function> found_;
  std::string app_folder_;
};

/**
 * A function's name for a narrow place: `owl::media::Thumbs::make` of
 * `void owl::media::Thumbs::make<int>(QString const&, int) const`.
 */
std::string shortName(std::string_view name);

}  // namespace owl::core::profiler

#endif  // OWL_CORE_PROFILER_SYMBOLS_H
