// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.util.Log;

// Keeps Image Board Helper's server answering while the app is in the
// background (src/bridgeserver.cpp calls the static methods through JNI): a
// foreground service of type specialUse with an ongoing notification, so
// Android doesn't kill the app (lmkd takes cached apps first) while the user
// is in Firefox and the userscript calls 127.0.0.1:8745. On while the
// settings switch the server on. The notification says what the last request
// did and when (update()). No wake lock: the server only waits, and
// DownloadService and ReduceService hold their own while they work.
public class BridgeService extends Service {
    private static final String TAG = "BridgeService";
    private static final String CHANNEL = "bridge";
    private static final int NOTIFICATION = 4;

    // In the foreground with its notification. Read and written on the main
    // thread only (update() posts there), so a late update can't post the
    // notification again after the service went.
    private static boolean shown = false;

    // From the app on screen: Android refuses to start a foreground service
    // from the background. when: the last contact, in ms since the epoch (0
    // for none). False when it refused all the same.
    public static boolean start(Context context, String title, String text,
                                long when) {
        Intent intent = new Intent(context, BridgeService.class)
                .putExtra("title", title)
                .putExtra("text", text)
                .putExtra("when", when);
        try {
            context.startForegroundService(intent);
            return true;
        } catch (RuntimeException e) {
            // ForegroundServiceStartNotAllowedException (the app left the
            // screen meanwhile) or SecurityException.
            Log.w(TAG, "not started: " + e);
            return false;
        }
    }

    // The notification's new text, from any thread and with the app in the
    // background (where a new start() would be refused): the same id, so it
    // replaces the old one. Nothing once the service is gone.
    public static void update(Context context, String title, String text,
                              long when) {
        Context app = context.getApplicationContext();
        new Handler(Looper.getMainLooper()).post(() -> {
            if (!shown) return;
            app.getSystemService(NotificationManager.class)
                    .notify(NOTIFICATION, build(app, title, text, when));
        });
    }

    public static void stop(Context context) {
        context.stopService(new Intent(context, BridgeService.class));
    }

    // The APK's version name, for the server's status; empty if unknown.
    public static String versionName(Context context) {
        try {
            String name = context.getPackageManager()
                    .getPackageInfo(context.getPackageName(), 0).versionName;
            return name != null ? name : "";
        } catch (PackageManager.NameNotFoundException e) {
            return "";
        }
    }

    private static Notification build(Context context, String title,
                                      String text, long when) {
        NotificationManager manager =
                context.getSystemService(NotificationManager.class);
        if (manager.getNotificationChannel(CHANNEL) == null) {
            manager.createNotificationChannel(new NotificationChannel(
                    CHANNEL, "Image Board Helper server",
                    NotificationManager.IMPORTANCE_LOW));
        }
        Intent open = context.getPackageManager()
                .getLaunchIntentForPackage(context.getPackageName());
        PendingIntent tap = PendingIntent.getActivity(
                context, 0, open, PendingIntent.FLAG_IMMUTABLE);
        Notification.Builder builder = new Notification.Builder(context, CHANNEL)
                .setSmallIcon(android.R.drawable.stat_sys_download_done)
                .setContentTitle(title)
                .setContentText(text)
                .setContentIntent(tap)
                .setCategory(Notification.CATEGORY_SERVICE)
                .setOngoing(true)
                .setOnlyAlertOnce(true);
        // The last contact, which Android shows as "2 min"; none before one.
        if (when > 0) {
            builder.setWhen(when).setShowWhen(true);
        } else {
            builder.setShowWhen(false);
        }
        return builder.build();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        String title = intent != null ? intent.getStringExtra("title") : null;
        String text = intent != null ? intent.getStringExtra("text") : null;
        long when = intent != null ? intent.getLongExtra("when", 0) : 0;
        try {
            startForeground(NOTIFICATION,
                    build(this, title != null ? title : "Image Board Helper",
                          text != null ? text : "127.0.0.1:8745", when),
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
            shown = true;
        } catch (RuntimeException e) {
            // The app went to the background between start() and here:
            // Android refuses, and an exception here would end the app.
            Log.w(TAG, "startForeground refused: " + e);
            stopSelf();
        }
        // Killed with the app, it has nothing to come back for.
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy() {
        // The notification goes with the service; no update brings it back.
        shown = false;
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
