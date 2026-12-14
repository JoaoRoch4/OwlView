// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.provider.DocumentsContract

// Asks Android's folder picker for a folder another app keeps to itself (the
// file browser's "Termux" place: Termux's home, through Termux's documents
// provider), opened at that folder, and keeps the grant for good. An activity
// of its own, invisible, because only an activity gets the picker's answer;
// src/filebrowser.cpp starts it and finds the grant in the persisted URI
// permissions once the app is back on screen. Qt's FolderDialog can't do it:
// it passes the starting folder as a string, which the picker ignores.
class TreePicker : Activity() {
    companion object {
        // The folder to open the picker at, as a document URI.
        const val EXTRA_INITIAL = "initial"

        // A Settings' folder (src/storage/folderpicker.h: a downloads'
        // folder, DownloadManager::FolderKind, or the tag scan's): the URI
        // picked goes straight back to picked(), and no grant is kept (they
        // work by path). -1, absent: Termux's place, as before.
        const val EXTRA_PURPOSE = "purpose"

        private const val PICK = 1

        // Registered by src/folderpicker.cpp on TreePicker: @JvmStatic makes
        // it a static native method of this class, not of the companion.
        @JvmStatic
        private external fun picked(purpose: Int, uri: String?)
    }

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        if (state != null) return // Recreated while the picker is up.
        val pick = Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
        intent.getStringExtra(EXTRA_INITIAL)?.let {
            pick.putExtra(DocumentsContract.EXTRA_INITIAL_URI, Uri.parse(it))
        }
        @Suppress("DEPRECATION") // The picker's answer comes to this activity.
        startActivityForResult(pick, PICK)
    }

    @Deprecated("Activity's own, called with the picker's answer")
    override fun onActivityResult(request: Int, result: Int, data: Intent?) {
        val purpose = intent.getIntExtra(EXTRA_PURPOSE, -1)
        val uri = data?.data
        if (request == PICK && result == RESULT_OK && uri != null) {
            if (purpose >= 0) {
                picked(purpose, uri.toString())
            } else {
                val flags = data.flags and
                    (Intent.FLAG_GRANT_READ_URI_PERMISSION or
                        Intent.FLAG_GRANT_WRITE_URI_PERMISSION)
                try {
                    contentResolver.takePersistableUriPermission(uri, flags)
                } catch (_: SecurityException) {
                    // Not persistable: nothing kept, the browser asks again.
                }
            }
        }
        finish()
    }
}
