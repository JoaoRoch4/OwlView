// SPDX-License-Identifier: BSD-3-Clause

#ifndef POWERSTATE_H
#define POWERSTATE_H

#include <optional>

/**
 * @file
 * The phone's power, for work nobody waits for, and for the video's
 * statistics (PowerState.kt). Each call
 * asks Android's own process: never on the GUI thread.
 */
namespace owl::android::app {

/** Whether the phone is charging; true off Android. */
bool charging();
/** Whether it is warm enough for Android to hold it back; false off Android. */
bool hot();

/** The battery now, and the heat it tells of. */
struct Battery {
  int percent = -1;       /**< Its charge; -1 when unknown. */
  double celsius = 0;     /**< Its temperature; 0 when unknown. */
  bool held_back = false; /**< Android slows the phone down for its heat. */

  friend bool operator==(const Battery&, const Battery&) = default;
};
/** Nothing off Android, or when it doesn't say. */
std::optional<Battery> battery();

}  // namespace owl::android::app

#endif  // POWERSTATE_H
