// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_MEMORYMANAGEMENT_H
#define CODEINDEX_MEMORYMANAGEMENT_H

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace codeindex {

/**
 * The name the compiler gives `T`, read from `__PRETTY_FUNCTION__` (the
 * user's ImGui program's TypeNameOf). Text with static storage, the same in
 * every unit, so it keys a type without RTTI (parser.cpp is built without
 * it). Two types that print alike, such as an anonymous namespace's in two
 * files, share it.
 */
template <class T>
constexpr std::string_view typeNameOf() {
  constexpr std::string_view signature = __PRETTY_FUNCTION__;
  constexpr std::string_view key = "T = ";
  constexpr std::size_t start = signature.find(key) + key.size();
  constexpr std::size_t end = signature.find_first_of(";]", start);
  return signature.substr(start, end - start);
}

/**
 * Owns the program's long-lived objects, one per type, and frees them last
 * first (the idea of the user's ImGui program's MemoryManagement, without
 * the singleton). A second Push or Adopt of a type it already holds gives
 * back the one it has. With `verbose`, each object made or freed is a line
 * on stderr.
 */
class MemoryManagement {
 public:
  explicit MemoryManagement(bool verbose = false);
  /** ReleaseAll(). */
  ~MemoryManagement();

  MemoryManagement(const MemoryManagement&) = delete;
  MemoryManagement& operator=(const MemoryManagement&) = delete;

  /** The `T` it holds, else a new one built from `args`. */
  template <class T, class... A>
  T& Push(std::string_view name, A&&... args);
  /** The `T` it holds (`object` is then dropped), else `object`. */
  template <class T>
  T& Adopt(std::string_view name, std::unique_ptr<T> object);
  /** The `T` it holds, or null. */
  template <class T>
  [[nodiscard]] T* Get() const;
  /** Frees the `T` it holds, now. */
  template <class T>
  void Release();
  /** Frees everything, the newest first. */
  void ReleaseAll();
  /** How many objects it holds. */
  [[nodiscard]] std::size_t objectCount() const;
  /** The sum of their `sizeof`. */
  [[nodiscard]] std::size_t totalBytes() const;

 private:
  struct Entry {
    std::shared_ptr<void> object; /**< Keeps the type's own deleter. */
    std::string_view type;        /**< typeNameOf() of it. */
    std::size_t bytes = 0;
    std::string name;
  };

  [[nodiscard]] void* find(std::string_view type) const;
  void* add(Entry entry);
  void release(std::string_view type);

  bool verbose_;
  std::vector<Entry> entries_;
};

template <class T, class... A>
T& MemoryManagement::Push(std::string_view name, A&&... args) {
  if (T* held = Get<T>()) return *held;
  return Adopt<T>(name, std::make_unique<T>(std::forward<A>(args)...));
}

template <class T>
T& MemoryManagement::Adopt(std::string_view name, std::unique_ptr<T> object) {
  if (T* held = Get<T>()) return *held;
  return *static_cast<T*>(
      add(Entry{.object = std::shared_ptr<T>(std::move(object)),
                .type = typeNameOf<T>(),
                .bytes = sizeof(T),
                .name = std::string(name)}));
}

template <class T>
T* MemoryManagement::Get() const {
  return static_cast<T*>(find(typeNameOf<T>()));
}

template <class T>
void MemoryManagement::Release() {
  release(typeNameOf<T>());
}

}  // namespace codeindex

#endif  // CODEINDEX_MEMORYMANAGEMENT_H
