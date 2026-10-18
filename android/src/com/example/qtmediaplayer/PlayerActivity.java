// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.content.Intent;

import org.qtproject.qt.android.bindings.QtActivity;

// Qt's activity, plus "Open with" while the app runs: the manifest's
// ACTION_VIEW filters (videos, audio, pictures, stream links) bring the one
// activity back (launchMode singleTask) and hand the new intent here, which
// passes its URI to src/openwith.cpp. A cold start reads getIntent() there.
public class PlayerActivity extends QtActivity {
    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        if (!Intent.ACTION_VIEW.equals(intent.getAction()) || intent.getData() == null) {
            return;
        }
        try {
            opened(intent.getData().toString());
        } catch (UnsatisfiedLinkError e) {
            // Not registered yet (the QML hasn't loaded): the start intent's
            // reading picks it up.
        }
    }

    // Registered by OpenWith (src/openwith.cpp).
    private static native void opened(String uri);
}
