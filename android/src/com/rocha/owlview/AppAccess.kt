// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.Manifest
import android.app.Activity
import android.app.ActivityManager
import android.app.AppOpsManager
import android.app.NotificationManager
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.pm.PermissionInfo
import android.net.Uri
import android.os.Build
import android.os.Environment
import android.os.PowerManager
import android.os.Process
import android.provider.MediaStore
import android.provider.Settings
import rikka.shizuku.Shizuku

// The app's permissions and the Android accesses the settings panel lists
// (src/appaccess.cpp), in Kotlin since 2026-11-28 (the user's request: "o
// código das permissões todo em kotlin"): whether each is held, the way to
// ask for it, and what is asked at start. The gallery's permissions and
// Shizuku's are asked in the app; the others only on their own Settings
// screen, opened here for this app (checked on the phone, 2026-11-16: each
// action answers on ColorOS, but Wi-Fi control has no screen of its own, so
// it opens the app's details).
//
// Bubbles, live updates, nearby devices and external storage came on
// 2026-12-23 (the user: "Adicione a permissao das bolhas, dispositivos por
// perto e armazenamento externo e otg", "E mostrar atualizações ao vivo em
// alertas"), asked only from the panel ("Pede a permissao no menu de
// permissões"), never at start.
object AppAccess {
    // The gallery's permissions (the user's request of 2026-11-16): videos,
    // music and pictures, asked at start; "All files access" when an action
    // needs it (src/filebrowser.cpp, src/fileactions.cpp) or a card or a USB
    // drive is plugged in (ExternalVolumes.kt).
    private val MEDIA_PERMISSIONS = arrayOf(
        Manifest.permission.READ_MEDIA_VIDEO,
        Manifest.permission.READ_MEDIA_AUDIO,
        Manifest.permission.READ_MEDIA_IMAGES,
        Manifest.permission.READ_MEDIA_VISUAL_USER_SELECTED,
    )
    // Android's one question for "Nearby devices". The local network joined
    // it on Android 17, which knows the name; an older one would answer it
    // as refused for good.
    private val NEARBY_PERMISSIONS = buildList {
        add(Manifest.permission.BLUETOOTH_CONNECT)
        add(Manifest.permission.BLUETOOTH_SCAN)
        add(Manifest.permission.BLUETOOTH_ADVERTISE)
        add(Manifest.permission.NEARBY_WIFI_DEVICES)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.CINNAMON_BUN) {
            add(Manifest.permission.ACCESS_LOCAL_NETWORK)
        }
    }.toTypedArray()
    private const val REQUEST_MEDIA = 4201
    private const val REQUEST_SHIZUKU = 4202
    private const val REQUEST_SHIZUKU_FROM_SETTINGS = 4203
    private const val REQUEST_NEARBY = 4204
    private const val REQUEST_NEARBY_FOR_ADB = 4205

    // Whether Android would have explained the nearby question as it was
    // asked: only after a first refusal (answered()).
    private var nearbyExplained = false

    // Whether the app holds the access key names (src/appaccess.cpp's keys).
    @JvmStatic
    fun granted(context: Context, key: String): Boolean = when (key) {
        "media" -> hasMediaAccess(context)
        "battery" -> context.getSystemService(PowerManager::class.java)
            .isIgnoringBatteryOptimizations(context.packageName)
        "background" -> !context.getSystemService(ActivityManager::class.java)
            .isBackgroundRestricted
        // A card's and a USB drive's files are behind the same access.
        "allFiles", "externalStorage" -> Environment.isExternalStorageManager()
        "manageMedia" -> MediaStore.canManageMedia(context)
        "writeSettings" -> Settings.System.canWrite(context)
        "usage" -> opAllowed(context, AppOpsManager.OPSTR_GET_USAGE_STATS,
                             Manifest.permission.PACKAGE_USAGE_STATS)
        "overlay" -> Settings.canDrawOverlays(context)
        "pictureInPicture" ->
            opAllowed(context, AppOpsManager.OPSTR_PICTURE_IN_PICTURE, null)
        "bubbles" -> context.getSystemService(NotificationManager::class.java).run {
            areBubblesEnabled() &&
                bubblePreference != NotificationManager.BUBBLE_PREFERENCE_NONE
        }
        "liveUpdates" -> context.getSystemService(NotificationManager::class.java)
            .canPostPromotedNotifications()
        "nearby" -> NEARBY_PERMISSIONS.all {
            context.checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED
        }
        "wifi" -> opAllowed(context, "android:change_wifi_state",
                            Manifest.permission.CHANGE_WIFI_STATE)
        // Asked of adbd itself: Android may have forgotten the app.
        "adb" -> AdbShell.works(context)
        "shizuku" -> try {
            shizukuRuns() &&
                Shizuku.checkSelfPermission() == PackageManager.PERMISSION_GRANTED
        } catch (e: RuntimeException) {
            false
        }
        else -> false
    }

    // Whether Shizuku's service is there, by what this process knows of it:
    // the library lets go of the binder when the service dies. pingBinder()
    // asks the service itself and waits, and ColorOS freezes an idle one.
    @JvmStatic
    fun shizukuRuns(): Boolean = Shizuku.getBinder()?.isBinderAlive == true

    // Asks for the access key names: Android's question where there is one,
    // else its Settings screen for this app.
    @JvmStatic
    fun request(activity: Activity, key: String) {
        when (key) {
            "media" -> if (!askMediaAccess(activity)) {
                openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
            }
            // Android's question; once granted, the app's page, where it can
            // be switched back.
            "battery" -> openForApp(
                activity,
                if (granted(activity, "battery")) {
                    Settings.ACTION_APPLICATION_DETAILS_SETTINGS
                } else {
                    Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS
                },
            )
            // No screen of its own: the app's page, its battery usage.
            "background" ->
                openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
            "allFiles", "externalStorage" -> openForApp(
                activity, Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION)
            "manageMedia" -> openForApp(activity, Settings.ACTION_REQUEST_MANAGE_MEDIA)
            "writeSettings" -> openForApp(activity, Settings.ACTION_MANAGE_WRITE_SETTINGS)
            "usage" -> openForApp(activity, Settings.ACTION_USAGE_ACCESS_SETTINGS)
            "overlay" -> openForApp(activity, Settings.ACTION_MANAGE_OVERLAY_PERMISSION)
            "pictureInPicture" ->
                openForApp(activity, "android.settings.PICTURE_IN_PICTURE_SETTINGS")
            "bubbles" ->
                openNotices(activity, Settings.ACTION_APP_NOTIFICATION_BUBBLE_SETTINGS)
            "liveUpdates" ->
                openNotices(activity, Settings.ACTION_APP_NOTIFICATION_PROMOTION_SETTINGS)
            "nearby" -> askNearby(activity)
            "wifi" -> openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
            "adb" -> requestAdb(activity)
            "shizuku" -> requestShizuku(activity)
            // The buttons under the rows (AppAccess::run()).
            "appPage" -> openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
            "resetPermissions" -> resetPermissions(activity)
            // All the app keeps, the permissions too; Android ends the app.
            "resetApp" -> activity.getSystemService(ActivityManager::class.java)
                .clearApplicationUserData()
        }
    }

    // Gives back every permission Android asked the user about, and closes
    // the app: Android takes them once its processes are gone, and the next
    // start asks again. The accesses with a screen of their own (All files
    // among them) aren't the app's to give back.
    private fun resetPermissions(activity: Activity) {
        val packages = activity.packageManager
        val app = packages.getPackageInfo(
            activity.packageName,
            PackageManager.PackageInfoFlags.of(PackageManager.GET_PERMISSIONS.toLong()),
        )
        val held = app.requestedPermissions.orEmpty().filter {
            activity.checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED &&
                isAsked(packages, it)
        }
        if (held.isNotEmpty()) activity.revokeSelfPermissionsOnKill(held)
        AppExit.close(activity)
    }

    // Whether Android asks the user for it (a runtime permission).
    private fun isAsked(packages: PackageManager, permission: String): Boolean = try {
        packages.getPermissionInfo(permission, 0).protection ==
            PermissionInfo.PROTECTION_DANGEROUS
    } catch (e: PackageManager.NameNotFoundException) {
        false // One this Android doesn't know.
    }

    // Whether the app may read the phone's videos, music and pictures: the
    // gallery's permissions, or "All files access" (src/filebrowser.cpp).
    @JvmStatic
    fun hasMediaAccess(context: Context): Boolean =
        Environment.isExternalStorageManager() ||
            context.checkSelfPermission(Manifest.permission.READ_MEDIA_VIDEO) ==
            PackageManager.PERMISSION_GRANTED

    // Asks for the gallery's permissions unless they (or "All files access")
    // are there; whether it asked. Android stops showing the question after
    // two refusals.
    @JvmStatic
    fun askMediaAccess(activity: Activity): Boolean {
        if (hasMediaAccess(activity)) return false
        activity.requestPermissions(MEDIA_PERMISSIONS, REQUEST_MEDIA)
        return true
    }

    // PlayerActivity.onCreate: the gallery's permissions, then (once they
    // are answered, or at once when held) the rest.
    @JvmStatic
    fun askAtStart(activity: Activity) {
        if (!askMediaAccess(activity)) askNext(activity)
    }

    // PlayerActivity.onRequestPermissionsResult: one question at a time,
    // the others after the gallery's.
    @JvmStatic
    fun answered(activity: Activity, requestCode: Int) {
        when (requestCode) {
            REQUEST_MEDIA -> askNext(activity)
            // Refused with nothing to explain, before or after: Android no
            // longer shows the question, so the app's page has the switch.
            REQUEST_NEARBY, REQUEST_NEARBY_FOR_ADB -> if (requestCode == REQUEST_NEARBY_FOR_ADB &&
                AdbShell.mayFind(activity)
            ) {
                requestAdb(activity)
            } else if (!granted(activity, "nearby") &&
                !nearbyExplained && !explainsNearby(activity)
            ) {
                openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
            }
        }
    }

    // Settings' nearby row: Android's question; once granted, the app's page,
    // where it can be switched back.
    private fun askNearby(activity: Activity) {
        if (granted(activity, "nearby")) {
            openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
            return
        }
        nearbyExplained = explainsNearby(activity)
        activity.requestPermissions(NEARBY_PERMISSIONS, REQUEST_NEARBY)
    }

    // Settings' ADB row: the pairing (AdbPairReceiver.kt), once the app may
    // look for adbd's port on the local network and show the notification
    // that takes the code. The app never switches Wireless debugging on.
    private fun requestAdb(activity: Activity) {
        if (AdbShell.needsCode(activity)) {
            if (!AdbShell.mayFind(activity)) {
                nearbyExplained = explainsNearby(activity)
                activity.requestPermissions(NEARBY_PERMISSIONS, REQUEST_NEARBY_FOR_ADB)
                return
            }
            if (!activity.getSystemService(NotificationManager::class.java).areNotificationsEnabled()) {
                openNotices(activity, Settings.ACTION_APP_NOTIFICATION_SETTINGS)
                return
            }
        }
        AdbPairReceiver.start(activity)
    }

    private fun explainsNearby(activity: Activity): Boolean =
        NEARBY_PERMISSIONS.any { activity.shouldShowRequestPermissionRationale(it) }

    // What is asked after the gallery's permissions: Shizuku's, then "All
    // files access" while a card or a USB drive is plugged in (the user,
    // 2026-12-22: "pede permissao de media externa", "e otg"), or else the
    // background, one screen of Settings per start.
    private fun askNext(activity: Activity) {
        askShizuku()
        if (!granted(activity, "allFiles") && ExternalVolumes.list(activity).isNotEmpty()) {
            request(activity, "allFiles")
        } else {
            askBackground(activity)
        }
    }

    // Battery optimization, then the background restriction: ColorOS stops
    // an optimized or restricted app in the background (playback, downloads,
    // conversions). Asked at every start while either is on (the user's
    // request of 2026-11-16), one per start; Settings' Permissions section
    // has both.
    private fun askBackground(activity: Activity) {
        if (!granted(activity, "battery")) {
            request(activity, "battery")
        } else if (!granted(activity, "background")) {
            request(activity, "background")
        }
    }

    // Shizuku's permission, asked once its service answers (it may not run,
    // or not be installed: then nothing happens). The debug bridge's system
    // reports use it (ShizukuReports.kt).
    private fun askShizuku() {
        Shizuku.addBinderReceivedListenerSticky(object : Shizuku.OnBinderReceivedListener {
            override fun onBinderReceived() {
                Shizuku.removeBinderReceivedListener(this)
                try {
                    if (!Shizuku.isPreV11() &&
                        Shizuku.checkSelfPermission() != PackageManager.PERMISSION_GRANTED &&
                        !Shizuku.shouldShowRequestPermissionRationale()
                    ) {
                        Shizuku.requestPermission(REQUEST_SHIZUKU)
                    }
                } catch (e: RuntimeException) {
                    // Its service went away meanwhile.
                }
            }
        })
    }

    // Settings' Shizuku row: its question while it runs, else its app.
    private fun requestShizuku(activity: Activity) {
        try {
            if (shizukuRuns()) {
                Shizuku.requestPermission(REQUEST_SHIZUKU_FROM_SETTINGS)
                return
            }
        } catch (e: RuntimeException) {
            // Gone meanwhile: its app below.
        }
        activity.packageManager.getLaunchIntentForPackage(BuildConfig.OWL_SHIZUKU_PACKAGE)
            ?.let { activity.startActivity(it) }
    }

    // An app op allowed for the app; at its default mode, the permission
    // behind it (if any) decides.
    private fun opAllowed(context: Context, op: String, permission: String?): Boolean {
        val ops = context.getSystemService(AppOpsManager::class.java)
        val mode = try {
            ops.unsafeCheckOpNoThrow(op, Process.myUid(), context.packageName)
        } catch (e: IllegalArgumentException) {
            return false // An op this Android doesn't know.
        }
        if (mode == AppOpsManager.MODE_DEFAULT && permission != null) {
            return context.checkSelfPermission(permission) ==
                PackageManager.PERMISSION_GRANTED
        }
        return mode == AppOpsManager.MODE_ALLOWED
    }

    // One of the notifications' screens, which take the app's name as an
    // extra, not as the address; the app's notifications when this phone
    // doesn't have it, and its details as the last resort.
    private fun openNotices(activity: Activity, action: String) {
        for (screen in arrayOf(action, Settings.ACTION_APP_NOTIFICATION_SETTINGS)) {
            try {
                activity.startActivity(
                    Intent(screen).putExtra(Settings.EXTRA_APP_PACKAGE, activity.packageName))
                return
            } catch (e: RuntimeException) {
                // The next one.
            }
        }
        openForApp(activity, Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
    }

    // action's Settings screen, for this app; the app's details, where every
    // access is, when this phone has no such screen.
    private fun openForApp(activity: Activity, action: String) {
        val app = Uri.parse("package:" + activity.packageName)
        try {
            activity.startActivity(Intent(action, app))
        } catch (e: RuntimeException) {
            activity.startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, app))
        }
    }
}
