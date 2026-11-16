// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.Manifest;
import android.app.Activity;
import android.app.ActivityManager;
import android.app.AppOpsManager;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Environment;
import android.os.PowerManager;
import android.os.Process;
import android.provider.MediaStore;
import android.provider.Settings;

import rikka.shizuku.Shizuku;

// The Android accesses the settings panel lists (src/appaccess.cpp): whether
// each is held, and the way to ask for it. The gallery's permissions and
// Shizuku's are asked in the app; the others only on their own Settings
// screen, opened here for this app (checked on the phone, 2026-11-16: each
// action answers on ColorOS, but Wi-Fi control has no screen of its own, so
// it opens the app's details).
public final class AppAccess {
    private AppAccess() {}

    public static boolean granted(Context context, String key) {
        switch (key) {
            case "media":
                return Environment.isExternalStorageManager()
                    || context.checkSelfPermission(Manifest.permission.READ_MEDIA_VIDEO)
                           == PackageManager.PERMISSION_GRANTED;
            case "battery":
                return context.getSystemService(PowerManager.class)
                    .isIgnoringBatteryOptimizations(context.getPackageName());
            case "background":
                return !context.getSystemService(ActivityManager.class)
                    .isBackgroundRestricted();
            case "allFiles":
                return Environment.isExternalStorageManager();
            case "manageMedia":
                return MediaStore.canManageMedia(context);
            case "writeSettings":
                return Settings.System.canWrite(context);
            case "usage":
                return opAllowed(context, AppOpsManager.OPSTR_GET_USAGE_STATS,
                                 Manifest.permission.PACKAGE_USAGE_STATS);
            case "overlay":
                return Settings.canDrawOverlays(context);
            case "pictureInPicture":
                return opAllowed(context, AppOpsManager.OPSTR_PICTURE_IN_PICTURE, null);
            case "wifi":
                return opAllowed(context, "android:change_wifi_state",
                                 Manifest.permission.CHANGE_WIFI_STATE);
            case "shizuku":
                try {
                    return Shizuku.pingBinder()
                        && Shizuku.checkSelfPermission() == PackageManager.PERMISSION_GRANTED;
                } catch (RuntimeException e) {
                    return false;
                }
            default:
                return false;
        }
    }

    public static void request(Activity activity, String key) {
        switch (key) {
            case "media":
                if (!PlayerActivity.askMediaAccess(activity)) {
                    openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS);
                }
                break;
            case "battery":
                // Android's question; once granted, the app's page, where it
                // can be switched back.
                openForApp(activity, granted(activity, "battery")
                    ? Settings.ACTION_APPLICATION_DETAILS_SETTINGS
                    : Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS);
                break;
            case "background":
                // No screen of its own: the app's page, its battery usage.
                openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS);
                break;
            case "allFiles":
                openForApp(activity, Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
                break;
            case "manageMedia":
                openForApp(activity, Settings.ACTION_REQUEST_MANAGE_MEDIA);
                break;
            case "writeSettings":
                openForApp(activity, Settings.ACTION_MANAGE_WRITE_SETTINGS);
                break;
            case "usage":
                openForApp(activity, Settings.ACTION_USAGE_ACCESS_SETTINGS);
                break;
            case "overlay":
                openForApp(activity, Settings.ACTION_MANAGE_OVERLAY_PERMISSION);
                break;
            case "pictureInPicture":
                openForApp(activity, "android.settings.PICTURE_IN_PICTURE_SETTINGS");
                break;
            case "wifi":
                openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS);
                break;
            case "shizuku":
                try {
                    if (Shizuku.pingBinder()) {
                        Shizuku.requestPermission(4203);
                        break;
                    }
                } catch (RuntimeException e) {
                    // Gone meanwhile: its app below.
                }
                final Intent shizuku = activity.getPackageManager()
                    .getLaunchIntentForPackage("moe.shizuku.privileged.api");
                if (shizuku != null) activity.startActivity(shizuku);
                break;
            default:
                break;
        }
    }

    // An app op allowed for the app; at its default mode, the permission
    // behind it (if any) decides.
    private static boolean opAllowed(Context context, String op, String permission) {
        final AppOpsManager ops = context.getSystemService(AppOpsManager.class);
        final int mode;
        try {
            mode = ops.unsafeCheckOpNoThrow(op, Process.myUid(), context.getPackageName());
        } catch (IllegalArgumentException e) {
            return false;  // An op this Android doesn't know.
        }
        if (mode == AppOpsManager.MODE_DEFAULT && permission != null) {
            return context.checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED;
        }
        return mode == AppOpsManager.MODE_ALLOWED;
    }

    // action's Settings screen, for this app.
    private static void openForApp(Activity activity, String action) {
        final Intent intent = new Intent(action,
            Uri.parse("package:" + activity.getPackageName()));
        try {
            activity.startActivity(intent);
        } catch (RuntimeException e) {
            // No such screen here: the app's details, where every access is.
            activity.startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                Uri.parse("package:" + activity.getPackageName())));
        }
    }
}
