// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_CORE_PROFILER_CALLTREE_H
#define OWL_CORE_PROFILER_CALLTREE_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "sampler.h"
#include "symbols.h"

namespace owl::core::profiler {

/**
 * A recording's samples as one tree: the whole at the root, under it each
 * thread, under a thread the functions, each below its caller. How many
 * samples went through a function is how much of the processor it had, itself
 * and what it called: the flame graph draws just that.
 */
class CallTree {
 public:
  struct Node {
    int parent = -1;
    int depth = 0;
    std::string name;  /**< Whole. */
    std::string label; /**< Short (shortName()). */
    std::string file;
    Owner owner = Owner::kSystem;
    std::size_t total = 0;     /**< Samples in it and in what it called. */
    std::size_t self = 0;      /**< In it alone. */
    std::vector<int> children; /**< The heaviest first. */
  };

  /** A node's place in the graph, as fractions of the graph's width. */
  struct Block {
    int node = 0;
    int depth = 0;
    double left = 0;
    double width = 0;
    bool above = false; /**< A caller of the one the graph is of. */
  };

  /** Empty. */
  CallTree() = default;
  CallTree(const Recording& recording, Symbols& symbols);

  const std::vector<Node>& nodes() const { return nodes_; }
  std::size_t samples() const { return nodes_.empty() ? 0 : nodes_[0].total; }

  /**
   * The graph of node, as wide as everything: its callers over it, whole, and
   * what it called under it; nothing narrower than least.
   */
  std::vector<Block> blocks(int node, double least) const;

  /** The functions by the samples in them alone, at most count of them. */
  std::vector<std::pair<const Node*, std::size_t>> hottest(
      std::size_t count) const;

  /**
   * A line per stack, `thread;caller;function 12`: what flamegraph.pl and
   * speedscope.app open.
   */
  std::string folded() const;

 private:
  int under(int parent, std::uintptr_t key, const Function& function);

  std::vector<Node> nodes_;
  /** Only while it is made: a node by its caller and its function. */
  std::map<std::pair<int, std::uintptr_t>, int> made_;
};

/**
 * The functions of a sample, the innermost first, with the caller that only
 * the link register knows put where it goes.
 */
std::vector<const Function*> functionsOf(const Sample& sample,
                                         Symbols& symbols);

/**
 * A look's stacks as text: a line per thread, its name and id, and under it,
 * two spaces in, a line per function, the innermost first.
 */
std::vector<std::string> stackLines(const Recording& recording,
                                    Symbols& symbols);

}  // namespace owl::core::profiler

#endif  // OWL_CORE_PROFILER_CALLTREE_H
