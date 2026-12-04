// SPDX-License-Identifier: BSD-3-Clause

#ifndef NOTIFICATIONS_H
#define NOTIFICATIONS_H

namespace owl::android::notify {

/**
 * Android 13 and later show a foreground service's notification only with
 * POST_NOTIFICATIONS granted: asked once a run, at the first download or
 * conversion (DownloadService, ReduceService). Elsewhere it does nothing.
 */
void askForNotifications();

}  // namespace owl::android::notify

#endif  // NOTIFICATIONS_H
