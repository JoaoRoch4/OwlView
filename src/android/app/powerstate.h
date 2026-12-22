// SPDX-License-Identifier: BSD-3-Clause

#ifndef POWERSTATE_H
#define POWERSTATE_H

/**
 * @file
 * The phone's power, for work nobody waits for (PowerState.kt). Each call
 * asks Android's own process: never on the GUI thread.
 */
namespace owl::android::app {

/** Whether the phone is charging; true off Android. */
bool charging();
/** Whether it is warm enough for Android to hold it back; false off Android. */
bool hot();

}  // namespace owl::android::app

#endif  // POWERSTATE_H
