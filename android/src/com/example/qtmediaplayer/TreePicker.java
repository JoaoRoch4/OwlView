// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;

// Asks Android's folder picker for a folder another app keeps to itself (the
// file browser's "Termux" place: Termux's home, through Termux's documents
// provider), opened at that folder, and keeps the grant for good. An activity
// of its own, invisible, because only an activity gets the picker's answer;
// src/filebrowser.cpp starts it and finds the grant in the persisted URI
// permissions once the app is back on screen. Qt's FolderDialog can't do it:
// it passes the starting folder as a string, which the picker ignores.
public class TreePicker extends Activity {
    // The folder to open the picker at, as a document URI.
    public static final String EXTRA_INITIAL = "initial";
    // A downloads' folder (DownloadManager::FolderKind, src/folderpicker.cpp):
    // the URI picked goes straight back to picked(), and no grant is kept
    // (the downloads write by path). -1, absent: Termux's place, as before.
    public static final String EXTRA_PURPOSE = "purpose";

    private static native void picked(int purpose, String uri);
    private static final int PICK = 1;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (state != null) return;  // Recreated while the picker is up.
        final Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        final String initial = getIntent().getStringExtra(EXTRA_INITIAL);
        if (initial != null) {
            pick.putExtra(DocumentsContract.EXTRA_INITIAL_URI, Uri.parse(initial));
        }
        startActivityForResult(pick, PICK);
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        final int purpose = getIntent().getIntExtra(EXTRA_PURPOSE, -1);
        if (request == PICK && result == RESULT_OK && data != null
                && data.getData() != null && purpose >= 0) {
            picked(purpose, data.getData().toString());
        } else if (request == PICK && result == RESULT_OK && data != null
                && data.getData() != null) {
            final int flags = data.getFlags()
                    & (Intent.FLAG_GRANT_READ_URI_PERMISSION
                       | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
            try {
                getContentResolver().takePersistableUriPermission(data.getData(), flags);
            } catch (SecurityException e) {
                // Not persistable: nothing kept, the browser asks again.
            }
        }
        finish();
    }
}
