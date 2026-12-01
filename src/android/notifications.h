// SPDX-License-Identifier: BSD-3-Clause

#ifndef NOTIFICATIONS_H
#define NOTIFICATIONS_H

/**
 * Android 13 and later show a foreground service's notification only with
 * POST_NOTIFICATIONS granted: asked once a run, at the first download or
 * conversion (DownloadService, ReduceService). Elsewhere it does nothing.
 */
void askForNotifications();

#endif  // NOTIFICATIONS_H
