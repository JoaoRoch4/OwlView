// SPDX-License-Identifier: BSD-3-Clause

#include "calltree.h"

#include <algorithm>
#include <ranges>
#include <string>
#include <utility>

namespace owl::core::profiler {

std::vector<const Function*> functionsOf(const Sample& sample,
                                         Symbols& symbols) {
  std::vector<const Function*> functions;
  functions.reserve(sample.frames.size() + 1);
  for (std::size_t i = 0; i < sample.frames.size(); ++i) {
    // A caller's address is the one after its call, which may be the next
    // function's: one byte back is the call.
    const std::uintptr_t at = sample.frames[i] - (i == 0 ? 0 : 1);
    const Function& function = symbols.at(at);
    // Several in a row without a name, of one file, say no more than one.
    if (!functions.empty() && !function.known && !functions.back()->known &&
        function.start == functions.back()->start) {
      continue;
    }
    functions.push_back(&function);
    // Before a function has made its frame, and in one that makes none, the
    // caller is in the link register alone. Afterwards the register holds
    // the last call's way back, into the function itself.
    if (i == 0 && sample.link != 0 &&
        (sample.frames.size() < 2 || sample.link != sample.frames[1])) {
      const Function& caller = symbols.at(sample.link - 1);
      if (caller.known && caller.start != functions.front()->start) {
        functions.push_back(&caller);
      }
    }
  }
  return functions;
}

CallTree::CallTree(const Recording& recording, Symbols& symbols) {
  if (recording.samples.empty()) return;
  nodes_.push_back({});
  std::map<std::string, std::uintptr_t> thread_keys;
  Function deeper;
  deeper.name = "…";
  for (const Sample& sample : recording.samples) {
    const auto named = recording.threads.find(sample.thread);
    Function thread;
    thread.name = named == recording.threads.end() || named->second.empty()
                      ? "thread " + std::to_string(sample.thread)
                      : named->second;
    // Threads of one name are one block: a pool's.
    const std::uintptr_t key =
        thread_keys.try_emplace(thread.name, thread_keys.size()).first->second;
    std::vector<int> path{0, under(0, key, thread)};
    if (sample.cut) path.push_back(under(path.back(), 0, deeper));
    for (const Function* function :
         functionsOf(sample, symbols) | std::views::reverse) {
      path.push_back(under(path.back(), function->start, *function));
    }
    const auto weight = static_cast<std::size_t>(sample.weight);
    for (const int node : path) {
      nodes_[static_cast<std::size_t>(node)].total += weight;
    }
    nodes_[static_cast<std::size_t>(path.back())].self += weight;
  }
  made_.clear();
  for (Node& node : nodes_) {
    std::ranges::stable_sort(
        node.children, std::ranges::greater(), [this](int child) {
          return nodes_[static_cast<std::size_t>(child)].total;
        });
  }
}

int CallTree::under(int parent, std::uintptr_t key, const Function& function) {
  const auto [entry, fresh] = made_.try_emplace(
      std::pair(parent, key), static_cast<int>(nodes_.size()));
  if (fresh) {
    const int depth = nodes_[static_cast<std::size_t>(parent)].depth + 1;
    nodes_[static_cast<std::size_t>(parent)].children.push_back(entry->second);
    nodes_.push_back(
        {.parent = parent,
         .depth = depth,
         .name = function.name,
         .label = function.known ? shortName(function.name) : function.name,
         .file = function.file,
         .owner = function.owner,
         .children = {}});
  }
  return entry->second;
}

std::vector<CallTree::Block> CallTree::blocks(int node, double least) const {
  std::vector<Block> made;
  if (node < 0 || static_cast<std::size_t>(node) >= nodes_.size()) return made;
  const auto at = [this](int index) -> const Node& {
    return nodes_[static_cast<std::size_t>(index)];
  };
  for (int over = at(node).parent; over >= 0; over = at(over).parent) {
    made.push_back({.node = over,
                    .depth = at(over).depth,
                    .left = 0,
                    .width = 1,
                    .above = true});
  }
  std::ranges::reverse(made);
  const auto whole = static_cast<double>(at(node).total);
  // Each block's children start where it does, one after the other.
  std::vector<Block> open{{.node = node,
                           .depth = at(node).depth,
                           .left = 0,
                           .width = 1,
                           .above = false}};
  while (!open.empty()) {
    const Block block = open.back();
    open.pop_back();
    made.push_back(block);
    double left = block.left;
    std::vector<Block> next;
    for (const int child : at(block.node).children) {
      const double width = static_cast<double>(at(child).total) / whole;
      // The heaviest come first: the rest are narrower still.
      if (width < least) break;
      next.push_back({.node = child,
                      .depth = block.depth + 1,
                      .left = left,
                      .width = width,
                      .above = false});
      left += width;
    }
    for (const Block& child : next | std::views::reverse) open.push_back(child);
  }
  return made;
}

std::vector<std::pair<const CallTree::Node*, std::size_t>> CallTree::hottest(
    std::size_t count) const {
  std::map<std::pair<std::string_view, std::string_view>,
           std::pair<const Node*, std::size_t>>
      sums;
  for (const Node& node : nodes_) {
    if (node.self == 0) continue;
    auto& sum =
        sums.try_emplace({node.name, node.file}, &node, 0).first->second;
    sum.second += node.self;
  }
  std::vector<std::pair<const Node*, std::size_t>> list;
  for (const auto& sum : sums | std::views::values) list.push_back(sum);
  std::ranges::stable_sort(list, std::ranges::greater(),
                           &std::pair<const Node*, std::size_t>::second);
  if (list.size() > count) list.resize(count);
  return list;
}

std::string CallTree::folded() const {
  std::string text;
  for (const Node& node : nodes_) {
    if (node.self == 0) continue;
    std::vector<const Node*> path;
    for (const Node* at = &node; at->parent >= 0;
         at = &nodes_[static_cast<std::size_t>(at->parent)]) {
      path.push_back(at);
    }
    bool first = true;
    for (const Node* step : path | std::views::reverse) {
      if (!first) text += ';';
      first = false;
      // A ';' would part one name in two.
      std::string name = step->label;
      std::ranges::replace(name, ';', ',');
      text += name;
    }
    text += ' ' + std::to_string(node.self) + '\n';
  }
  return text;
}

std::vector<std::string> stackLines(const Recording& recording,
                                    Symbols& symbols) {
  std::vector<std::string> lines;
  std::string silent;
  for (const auto& [thread, name] : recording.threads) {
    const std::string title =
        (name.empty() ? "?" : name) + " (" + std::to_string(thread) + ")";
    const auto sample =
        std::ranges::find(recording.samples, thread, &Sample::thread);
    if (sample == recording.samples.end()) {
      silent += (silent.empty() ? "  " : ", ") + title;
      continue;
    }
    lines.push_back(title);
    for (const Function* function : functionsOf(*sample, symbols)) {
      lines.push_back("  " + (function->known ? shortName(function->name) +
                                                    "  " + function->file
                                              : function->name));
    }
    if (sample->cut) lines.emplace_back("  …");
  }
  if (!silent.empty()) {
    lines.emplace_back("No answer (they keep signals out, or ended)");
    lines.push_back(std::move(silent));
  }
  return lines;
}

}  // namespace owl::core::profiler
