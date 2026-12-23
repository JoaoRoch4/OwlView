// SPDX-License-Identifier: MIT

#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "av.hpp"

namespace vreduce {

/**
 * Whether a frame starts another scene. The phone's encoder doesn't look: it
 * wrote the new scene as changes to the old one, which didn't fit its rate,
 * and pieces of the old one stayed in the picture until the next keyframe,
 * up to 2 s later (the user, 2026-12-23: "só o reduzido fica com as linhas e
 * datamosh"). A scene that starts gets a keyframe.
 *
 * It compares the light of a coarse grid, and a cut is a change far past
 * those of the frames before it: what moves inside a scene, however fast,
 * changes it as much each time.
 */
class SceneCut {
 public:
  /** After a cut, the least time to another, in s: a flash isn't ten. */
  static constexpr double kLeast = 0.25;

  /** frame, shown at t s: the next one in order. The first one is no cut. */
  bool starts(const AVFrame& frame, double t);

 private:
  static constexpr std::size_t kColumns = 32;
  static constexpr std::size_t kRows = 18;
  /** The mean luma of each cell, from 0 to 1. */
  using Grid = std::array<float, kColumns * kRows>;

  static std::optional<Grid> gridOf(const AVFrame& frame);

  std::optional<Grid> before_;
  std::optional<float> usual_; /**< The change from frame to frame, lately. */
  std::optional<double> last_;
};

}  // namespace vreduce
