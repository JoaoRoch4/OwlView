// SPDX-License-Identifier: BSD-3-Clause
#ifndef PRIORITYRULE_H
#define PRIORITYRULE_H

#include <QtTypes>
#include <array>
#include <chrono>

/**
 * @file
 * Prioritize downloads' rule: whether one more Python (gallery-dl or yt-dlp)
 * may open, from the memory Android has free and what each kind weighs (the
 * user, 2026-12-27: "calcula quanto de memória o app pode gastar… para
 * determinar quantos processos vão abrir"; "põe o teto de 6"). Pure: the
 * DownloadManager samples, this decides.
 */
namespace owl::jobs {

/** The two Pythons, as RushSample's arrays index them. */
enum class PythonKind { kGalleryDl, kYtDlp };

/** No more Pythons than these at once, whatever the memory. */
inline constexpr int kPythonCap = 6;
/** Kept free above Android's threshold, for the app and the system. */
inline constexpr qint64 kMarginBytes = 256LL << 20;
/** A Python counts as measured this long after it opened (or at its end). */
inline constexpr std::chrono::seconds kMeasuredAfter{3};

/** What the rule decides on, indexed by PythonKind. */
struct RushSample {
  qint64 available = 0; /**< MemoryInfo.availMem. */
  qint64 threshold = 0; /**< MemoryInfo.threshold: low memory below it. */
  /** The most a Python of each kind was seen to hold; 0 when none was
   * measured yet. */
  std::array<qint64, 2> weight{};
  std::array<int, 2> running{}; /**< Open now, of each kind. */
  /** Open for less than kMeasuredAfter: not in available yet. */
  std::array<int, 2> young{};
};

/** Why a Python may open or not. */
enum class Verdict { kOpen, kWaitCap, kWaitMeasure, kWaitMemory };

/** What is free for one more: available - threshold - kMarginBytes - what
 * the young ones will still take (their kind's weight, or the heaviest kind's
 * when theirs isn't measured). May be negative. */
qint64 freeBytes(const RushSample& s);

/**
 * Whether a Python of kind may open: never past kPythonCap; the first of a
 * kind opens alone, to be measured, and the next waits for that; then only
 * when freeBytes() holds its kind's weight.
 */
Verdict mayOpen(const RushSample& s, PythonKind kind);

}  // namespace owl::jobs

#endif  // PRIORITYRULE_H
