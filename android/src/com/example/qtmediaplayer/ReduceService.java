// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;

// Keeps the app alive while a video is reduced to 1080p
// (src/reducemanager.cpp calls the static methods through JNI): a foreground
// service of the type Android 15 made for this, mediaProcessing (dataSync
// before), whose notification shows the progress, holding a partial wake lock
// so the conversion goes on with the screen off. Apart from DownloadService:
// its own channel and notification.
public class ReduceService extends Service {
    private static final String CHANNEL = "conversions";
    private static final int NOTIFICATION = 2;

    private PowerManager.WakeLock wakeLock;

    // From the app on screen (a tap on Reduce): Android refuses to start a
    // foreground service from the background.
    public static void start(Context context, String title, String text) {
        Intent intent = new Intent(context, ReduceService.class)
                .putExtra("title", title)
                .putExtra("text", text);
        context.startForegroundService(intent);
    }

    // Progress: the notification only, so it works from the background too.
    // percent < 0 shows an indeterminate bar.
    public static void update(Context context, String title, String text,
                              int percent) {
        NotificationManager manager =
                context.getSystemService(NotificationManager.class);
        manager.notify(NOTIFICATION, build(context, title, text, percent));
    }

    public static void stop(Context context) {
        context.stopService(new Intent(context, ReduceService.class));
    }

    private static Notification build(Context context, String title,
                                      String text, int percent) {
        NotificationManager manager =
                context.getSystemService(NotificationManager.class);
        if (manager.getNotificationChannel(CHANNEL) == null) {
            manager.createNotificationChannel(new NotificationChannel(
                    CHANNEL, "Conversions",
                    NotificationManager.IMPORTANCE_LOW));
        }
        Intent open = context.getPackageManager()
                .getLaunchIntentForPackage(context.getPackageName());
        PendingIntent tap = PendingIntent.getActivity(
                context, 0, open, PendingIntent.FLAG_IMMUTABLE);
        return new Notification.Builder(context, CHANNEL)
                .setSmallIcon(android.R.drawable.ic_popup_sync)
                .setContentTitle(title)
                .setContentText(text)
                .setProgress(100, Math.max(percent, 0), percent < 0)
                .setContentIntent(tap)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .build();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        String title = intent != null ? intent.getStringExtra("title") : "";
        String text = intent != null ? intent.getStringExtra("text") : "";
        Notification notification = build(this, title, text, -1);
        if (Build.VERSION.SDK_INT >= 35) {
            startForeground(NOTIFICATION, notification,
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROCESSING);
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(NOTIFICATION, notification,
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC);
        } else {
            startForeground(NOTIFICATION, notification);
        }
        if (wakeLock == null) {
            PowerManager power = getSystemService(PowerManager.class);
            wakeLock = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK,
                                         "qtmediaplayer:reduce");
            wakeLock.acquire();
        }
        return START_NOT_STICKY;
    }

    // Android 15 caps mediaProcessing (and dataSync) services at 6 hours a
    // day.
    @Override
    public void onTimeout(int startId, int foregroundServiceType) {
        stopSelf();
    }

    @Override
    public void onDestroy() {
        if (wakeLock != null && wakeLock.isHeld()) {
            wakeLock.release();
        }
        wakeLock = null;
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
