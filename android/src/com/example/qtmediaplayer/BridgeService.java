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
import android.os.IBinder;
import android.util.Log;

// Keeps Image Board Helper's server answering while the app is in the
// background (src/scriptbridge.cpp calls the static methods through JNI): a
// foreground service of type specialUse with an ongoing notification, so
// Android doesn't freeze the app while the user is in Firefox and the
// userscript calls 127.0.0.1:8745. On while the settings switch the server
// on. No wake lock: the server only waits, and DownloadService and
// ReduceService hold their own while they work.
public class BridgeService extends Service {
    private static final String TAG = "BridgeService";
    private static final String CHANNEL = "bridge";
    private static final int NOTIFICATION = 4;

    // From the app on screen: Android refuses to start a foreground service
    // from the background. False when it refused all the same.
    public static boolean start(Context context, String title, String text) {
        Intent intent = new Intent(context, BridgeService.class)
                .putExtra("title", title)
                .putExtra("text", text);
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
                                      String text) {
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
        return new Notification.Builder(context, CHANNEL)
                .setSmallIcon(android.R.drawable.stat_sys_download_done)
                .setContentTitle(title)
                .setContentText(text)
                .setContentIntent(tap)
                .setCategory(Notification.CATEGORY_SERVICE)
                .setShowWhen(false)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .build();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        String title = intent != null ? intent.getStringExtra("title") : null;
        String text = intent != null ? intent.getStringExtra("text") : null;
        try {
            startForeground(NOTIFICATION,
                    build(this, title != null ? title : "Image Board Helper",
                          text != null ? text : "127.0.0.1:8745"),
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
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
    public IBinder onBind(Intent intent) {
        return null;
    }
}
