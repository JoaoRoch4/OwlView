// SPDX-License-Identifier: BSD-3-Clause

#include "memorymanagement.h"

#include <algorithm>
#include <cstdio>
#include <print>
#include <utility>

namespace codeindex {

MemoryManagement::MemoryManagement(bool verbose) : verbose_(verbose) {}

MemoryManagement::~MemoryManagement() { ReleaseAll(); }

void MemoryManagement::ReleaseAll() {
  while (!entries_.empty()) {
    if (verbose_) {
      std::println(stderr, "[MemoryManagement] freeing '{}' ({})",
                   entries_.back().name, entries_.back().type);
    }
    // Out of the list first, as in release().
    const std::shared_ptr<void> object = std::move(entries_.back().object);
    entries_.pop_back();
  }
}

std::size_t MemoryManagement::objectCount() const { return entries_.size(); }

std::size_t MemoryManagement::totalBytes() const {
  std::size_t bytes = 0;
  for (const auto& entry : entries_) bytes += entry.bytes;
  return bytes;
}

void* MemoryManagement::find(std::string_view type) const {
  const auto found = std::ranges::find(entries_, type, &Entry::type);
  return found == entries_.end() ? nullptr : found->object.get();
}

void* MemoryManagement::add(Entry entry) {
  if (verbose_) {
    std::println(stderr, "[MemoryManagement] made '{}' ({}, {} bytes) at {}",
                 entry.name, entry.type, entry.bytes, entry.object.get());
  }
  return entries_.emplace_back(std::move(entry)).object.get();
}

void MemoryManagement::release(std::string_view type) {
  const auto found = std::ranges::find(entries_, type, &Entry::type);
  if (found == entries_.end()) return;
  if (verbose_) {
    std::println(stderr, "[MemoryManagement] freeing '{}' ({})", found->name,
                 found->type);
  }
  // Out of the list first: the destructor may look the list up.
  const std::shared_ptr<void> object = std::move(found->object);
  entries_.erase(found);
}

}  // namespace codeindex
