// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.app.Activity;
import android.content.ComponentName;
import android.content.Intent;
import android.widget.Toast;

import org.qtproject.qt.android.bindings.QtActivity;

// Qt's activity, plus "Open with" and the share sheet while the app runs:
// the manifest's ACTION_VIEW filters (videos, audio, pictures, stream links)
// and its two ACTION_SEND aliases (ShareDownload, SharePlay) bring the one
// activity back (launchMode singleTask) and hand the new intent here, which
// passes it to src/openwith.cpp. A cold start reads getIntent() there.
public class PlayerActivity extends QtActivity {
    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        try {
            if (Intent.ACTION_VIEW.equals(intent.getAction()) && intent.getData() != null) {
                opened(intent.getData().toString());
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
    private static native void opened(String uri);
    private static native void shared(String text, boolean download);
}
