// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.app.Activity;
import android.content.ComponentName;
import android.content.Intent;
import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;
import android.widget.Toast;

import org.qtproject.qt.android.bindings.QtActivity;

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
        // can't read the app.
        try {
            Os.setenv("QT_ANDROID_DISABLE_ACCESSIBILITY", "1", true);
        } catch (ErrnoException e) {
            // Left on: the app works as before.
        }
        super.onCreate(savedInstanceState);
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        try {
            if (Intent.ACTION_VIEW.equals(intent.getAction()) && intent.getData() != null) {
                final String mode = viewMode(intent);
                if (mode.isEmpty()) {
                    opened(intent.getData().toString(), titleOf(intent));
                } else {
                    fetch(intent.getData().toString(), mode.equals("reduce"));
                }
            } else if (Intent.ACTION_SEND.equals(intent.getAction())) {
                shared(sharedText(intent), isShareDownload(intent));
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
    private static native void opened(String uri, String title);
    private static native void shared(String text, boolean download);
    private static native void fetch(String link, boolean reduce);
}
