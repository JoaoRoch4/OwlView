// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.Manifest;
import android.app.Activity;
import android.content.ComponentName;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.os.Environment;
import android.system.ErrnoException;
import android.system.Os;
import android.view.Display;
import android.view.Window;
import android.view.WindowManager;
import android.widget.Toast;

import androidx.core.content.pm.ShortcutInfoCompat;
import androidx.core.content.pm.ShortcutManagerCompat;
import androidx.core.graphics.drawable.IconCompat;

import java.util.Arrays;
import java.util.Collections;

import org.qtproject.qt.android.bindings.QtActivity;

import rikka.shizuku.Shizuku;

// Qt's activity, plus "Open with" and the share sheet while the app runs:
// the manifest's ACTION_VIEW filters (videos, audio, pictures, stream links)
// and its two ACTION_SEND aliases (ShareDownload, SharePlay) bring the one
// activity back (launchMode singleTask) and hand the new intent here, which
// passes it to src/openwith.cpp. A cold start reads getIntent() there.
public class PlayerActivity extends QtActivity {
    // A link opened with this extra is downloaded instead of played:
    // "download", or "reduce" (downloaded, then converted to 1080p when past
    // the hardware decoder). Image Board Helper's ⬇ App and ⚡ 1080p send it
    // from the browser, on the ACTION_VIEW filter for stream links (the
    // browser opens only BROWSABLE ones, which the share aliases are not).
    public static final String EXTRA_MODE = "com.example.qtmediaplayer.extra.MODE";

    // The gallery's permissions (the user's request of 2026-11-16): videos,
    // music and pictures, asked at start; "All files access" only when an
    // action needs it (src/filebrowser.cpp, src/fileactions.cpp).
    public static final String[] MEDIA_PERMISSIONS = {
        Manifest.permission.READ_MEDIA_VIDEO,
        Manifest.permission.READ_MEDIA_AUDIO,
        Manifest.permission.READ_MEDIA_IMAGES,
        Manifest.permission.READ_MEDIA_VISUAL_USER_SELECTED,
    };
    private static final int REQUEST_MEDIA = 4201;
    private static final int REQUEST_SHIZUKU = 4202;

    // Qt's accessibility bridge kept on only with --a11y among the devArgs
    // extra (am start ... --es devArgs "--a11y"), in the debug app as in the
    // release one: optional in both since 2026-11-18 (the user's request).
    private boolean accessibilityWanted() {
        final String devArgs = getIntent() == null
                ? null : getIntent().getStringExtra("devArgs");
        return devArgs != null
                && Arrays.asList(devArgs.split(" ")).contains("--a11y");
    }

    // The system bars come back on their own when the window loses the
    // focus (a dialog, the shade): hidden again when it returns, if the
    // whole app is on the whole screen (FullScreen.kt).
    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) FullScreen.reapply(this);
    }

    @Override
    public void onCreate(Bundle savedInstanceState) {
        // Qt's accessibility bridge off, before QtActivity sets it up (its
        // AccessibilityManagerListener reads this with Os.getenv and then
        // never creates its view nor activates the native side). The bridge
        // answers Android's accessibility queries by blocking Android's main
        // thread on Qt's (QtNativeAccessibility.populateNode, screenRect,
        // languageTag…), and this phone runs three accessibility services
        // (Bitwarden, Microsoft Launcher, Termux:X11) that query all the
        // time. Each of the app's eight ANRs from 2026-10-23 to 25 was that
        // wait: Qt's thread busy laying out a rotation (bindings, a QML
        // garbage collection) or waiting on its render thread, so Android's
        // main thread couldn't apply the new orientation, the window stayed
        // half turned and input timed out after 5 s. The cost: TalkBack
        // can't read the app. Left on with --a11y in devArgs (the user's
        // choice, 2026-11-18; always on in the debug app for a few hours that
        // day), so uiautomator can read its buttons by name when Claude
        // drives it over adb.
        if (!accessibilityWanted()) {
            try {
                Os.setenv("QT_ANDROID_DISABLE_ACCESSIBILITY", "1", true);
            } catch (ErrnoException e) {
                // Left on: the app works as before.
            }
        }
        super.onCreate(savedInstanceState);
        publishShareTargets();
        if (!askMediaAccess(this)) askNext();
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions,
                                           int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        // One question at a time: the others after the gallery's.
        if (requestCode == REQUEST_MEDIA) askNext();
    }

    // The display's refresh rates at its resolution (its modes), for
    // ScreenRate (src/screenrate.cpp) to choose from: the app writes none in
    // its code (the user's rule of 2026-11-16).
    public static float[] refreshRates(Activity activity) {
        final Display display = activity.getDisplay();
        if (display == null) return new float[0];
        final Display.Mode current = display.getMode();
        final Display.Mode[] modes = display.getSupportedModes();
        final float[] rates = new float[modes.length];
        int count = 0;
        for (Display.Mode mode : modes) {
            if (sameSize(mode, current)) rates[count++] = mode.getRefreshRate();
        }
        return Arrays.copyOf(rates, count);
    }

    // The window's display mode at hz (one of refreshRates()), or Android's
    // own choice for 0: the screen's rate (ScreenRate), the interface at the
    // phone's own and a video alone in step with its frames.
    public static void setRefreshRate(Activity activity, float hz) {
        activity.runOnUiThread(() -> {
            final Display display = activity.getDisplay();
            if (display == null) return;
            final Display.Mode current = display.getMode();
            int id = 0;
            if (hz > 0) {
                for (Display.Mode mode : display.getSupportedModes()) {
                    if (sameSize(mode, current)
                        && Math.abs(mode.getRefreshRate() - hz) < 0.5f) {
                        id = mode.getModeId();
                        break;
                    }
                }
            }
            final Window window = activity.getWindow();
            final WindowManager.LayoutParams params = window.getAttributes();
            if (params.preferredDisplayModeId == id) return;
            params.preferredDisplayModeId = id;
            window.setAttributes(params);
        });
    }

    // The same resolution: a mode of another one would rescale the screen.
    private static boolean sameSize(Display.Mode mode, Display.Mode other) {
        return mode.getPhysicalWidth() == other.getPhysicalWidth()
            && mode.getPhysicalHeight() == other.getPhysicalHeight();
    }

    // Whether the app may read the phone's videos, music and pictures: the
    // gallery's permissions, or "All files access".
    public static boolean hasMediaAccess(Activity activity) {
        return Environment.isExternalStorageManager()
            || activity.checkSelfPermission(Manifest.permission.READ_MEDIA_VIDEO)
                   == PackageManager.PERMISSION_GRANTED;
    }

    // Asks for the gallery's permissions unless they (or "All files access")
    // are there; whether it asked. Android stops showing the question after
    // two refusals.
    public static boolean askMediaAccess(Activity activity) {
        if (hasMediaAccess(activity)) return false;
        activity.requestPermissions(MEDIA_PERMISSIONS, REQUEST_MEDIA);
        return true;
    }

    // What is asked after the gallery's permissions: Shizuku's, and the
    // background.
    private void askNext() {
        askShizuku();
        askBackground();
    }

    // Battery optimization, then the background restriction: ColorOS stops
    // an optimized or restricted app in the background (playback, downloads,
    // conversions). Asked at every start while either is on (the user's
    // request of 2026-11-16), one per start; Settings' Permissions section
    // has both. Until then the battery was asked once ever, at the first
    // play (MediaNotification).
    private void askBackground() {
        if (!AppAccess.granted(this, "battery")) {
            AppAccess.request(this, "battery");
        } else if (!AppAccess.granted(this, "background")) {
            AppAccess.request(this, "background");
        }
    }

    // Shizuku's permission, asked once its service answers (it may not run,
    // or not be installed: then nothing happens). Nothing uses it yet: asked
    // now for later work (the user's request of 2026-11-16).
    private void askShizuku() {
        Shizuku.addBinderReceivedListenerSticky(new Shizuku.OnBinderReceivedListener() {
            @Override
            public void onBinderReceived() {
                Shizuku.removeBinderReceivedListener(this);
                try {
                    if (!Shizuku.isPreV11()
                        && Shizuku.checkSelfPermission() != PackageManager.PERMISSION_GRANTED
                        && !Shizuku.shouldShowRequestPermissionRationale()) {
                        Shizuku.requestPermission(REQUEST_SHIZUKU);
                    }
                } catch (RuntimeException e) {
                    // Its service went away meanwhile.
                }
            }
        });
    }

    // "Play video" and "Download video" as share targets (res/xml/shortcuts.xml):
    // in the share sheet's first row, not among every app that takes text.
    private void publishShareTargets() {
        final IconCompat icon = IconCompat.createWithResource(this, getApplicationInfo().icon);
        final Intent open = new Intent(Intent.ACTION_MAIN).setClass(this, PlayerActivity.class);
        try {
            ShortcutManagerCompat.pushDynamicShortcut(this,
                new ShortcutInfoCompat.Builder(this, "share-play")
                    .setShortLabel("Play video")
                    .setIcon(icon)
                    .setIntent(open)
                    .setLongLived(true)
                    .setCategories(Collections.singleton(
                        "com.example.qtmediaplayer.category.SHARE_PLAY"))
                    .build());
            ShortcutManagerCompat.pushDynamicShortcut(this,
                new ShortcutInfoCompat.Builder(this, "share-download")
                    .setShortLabel("Download video")
                    .setIcon(icon)
                    .setIntent(open)
                    .setLongLived(true)
                    .setCategories(Collections.singleton(
                        "com.example.qtmediaplayer.category.SHARE_DOWNLOAD"))
                    .build());
        } catch (RuntimeException e) {
            // A launcher's limit or a busy ShortcutManager: the share sheet
            // still lists the two entries among the others.
        }
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        try {
            if (Intent.ACTION_VIEW.equals(intent.getAction()) && intent.getData() != null) {
                final String mode = viewMode(intent);
                if (mode.isEmpty()) {
                    // From the Image Board Helper (EXTRA_MODE "play"): it
                    // plays without asking to watch or download it.
                    opened(intent.getData().toString(), titleOf(intent),
                           intent.hasExtra(EXTRA_MODE));
                } else {
                    fetch(intent.getData().toString(), mode.equals("reduce"));
                }
            } else if (Intent.ACTION_SEND.equals(intent.getAction())) {
                shared(sharedText(intent), isShareDownload(intent));
            } else if (Intent.ACTION_APPLICATION_PREFERENCES.equals(intent.getAction())) {
                settingsAsked();  // The system's App info.
            }
        } catch (UnsatisfiedLinkError e) {
            // Not registered yet (the QML hasn't loaded): the start intent's
            // reading picks it up.
        }
    }

    // The text another app shared (a link, often after a title); null if
    // none.
    public static String sharedText(Intent intent) {
        final CharSequence text = intent.getCharSequenceExtra(Intent.EXTRA_TEXT);
        return text == null ? null : text.toString();
    }

    // The title an ACTION_VIEW came with (Intent.EXTRA_TITLE: the Image Board
    // Helper sends "rule34 <post>"), or "" without one.
    public static String titleOf(Intent intent) {
        final String title = intent.getStringExtra(Intent.EXTRA_TITLE);
        return title == null ? "" : title;
    }

    // An ACTION_VIEW's EXTRA_MODE when it asks for a download ("download" or
    // "reduce"); empty to play it, as any other value.
    public static String viewMode(Intent intent) {
        final String mode = intent.getStringExtra(EXTRA_MODE);
        return "download".equals(mode) || "reduce".equals(mode) ? mode : "";
    }

    // Whether intent came through the "Download video" entry.
    public static boolean isShareDownload(Intent intent) {
        final ComponentName component = intent.getComponent();
        return component != null && component.getClassName().endsWith(".ShareDownload");
    }

    // After "Download video": a word of what started, and the app it came
    // from back on screen; the download goes on in the background.
    public static void returnToSender(Activity activity, String message) {
        activity.runOnUiThread(() -> {
            Toast.makeText(activity, message, Toast.LENGTH_SHORT).show();
            activity.moveTaskToBack(true);
        });
    }

    // Registered by OpenWith (src/openwith.cpp).
    private static native void opened(String uri, String title, boolean fromScript);
    private static native void shared(String text, boolean download);
    private static native void fetch(String link, boolean reduce);
    private static native void settingsAsked();
}
