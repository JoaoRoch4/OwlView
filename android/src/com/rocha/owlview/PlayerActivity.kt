// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Activity
import android.content.Intent
import android.content.res.Configuration
import android.media.AudioManager
import android.os.Bundle
import android.system.ErrnoException
import android.system.Os
import android.widget.Toast
import androidx.core.content.pm.ShortcutInfoCompat
import androidx.core.content.pm.ShortcutManagerCompat
import androidx.core.graphics.drawable.IconCompat
import kotlin.concurrent.thread
import org.qtproject.qt.android.bindings.QtActivity

// Qt's activity, plus "Open with" and the share sheet while the app runs:
// the manifest's ACTION_VIEW filters (videos, audio, pictures, stream links)
// and its two ACTION_SEND aliases (ShareDownload, SharePlay) bring the one
// activity back (launchMode singleTask), as do ViewPicture, PlayMusic, Gallery
// and Files (a picture, a song, or a place of the app: placeOf), and hand the
// new intent here, which
// passes it to src/openwith.cpp. A cold start reads getIntent() there.
// What src/openwith.cpp calls are the companion's @JvmStatic functions and
// EXTRA_MODE (const: a static field of PlayerActivity), and the natives it
// registers on this class.
class PlayerActivity : QtActivity() {
    companion object {
        // A link opened with this extra is downloaded instead of played:
        // "download", or "reduce" (downloaded, then converted to 1080p when
        // past the hardware decoder). Image Board Helper's ⬇ App and ⚡ 1080p
        // send it from the browser, on the ACTION_VIEW filter for stream
        // links (the browser opens only BROWSABLE ones, which the share
        // aliases are not). The name stays the old package's: it is the
        // script's contract (CLAUDE.md, Image Board Helper), OWL_EXTRA_MODE of
        // src/core/addresses.h.
        const val EXTRA_MODE = BuildConfig.OWL_EXTRA_MODE

        // With EXTRA_MODE download or reduce, the image board's post the
        // file is: its page, its site's host and its id (OWL_EXTRA_POST_* of
        // src/core/addresses.h). The app keeps its tags with the file.
        const val EXTRA_POST_URL = BuildConfig.OWL_EXTRA_POST_URL
        const val EXTRA_POST_SITE = BuildConfig.OWL_EXTRA_POST_SITE
        const val EXTRA_POST_ID = BuildConfig.OWL_EXTRA_POST_ID

        // The text another app shared (a link, often after a title); null
        // if none.
        @JvmStatic
        fun sharedText(intent: Intent): String? = intent.getCharSequenceExtra(Intent.EXTRA_TEXT)?.toString()

        // The title an ACTION_VIEW came with (Intent.EXTRA_TITLE: the Image
        // Board Helper sends "rule34 <post>"), or "" without one.
        @JvmStatic
        fun titleOf(intent: Intent): String = intent.getStringExtra(Intent.EXTRA_TITLE) ?: ""

        // An ACTION_VIEW's EXTRA_MODE when it asks for a download
        // ("download" or "reduce"); empty to play it, as any other value.
        @JvmStatic
        fun viewMode(intent: Intent): String {
            val mode = intent.getStringExtra(EXTRA_MODE)
            if (mode == null && entryOf(intent) == "DownloadLink") return "download"
            return if (mode == "download" || mode == "reduce") mode else ""
        }

        // Whether the link comes with the answer already: Image Board
        // Helper's (EXTRA_MODE), or opened by the entry to watch it. The
        // rest is asked about in the app (LinkChoice.qml).
        @JvmStatic
        fun saysWhich(intent: Intent): Boolean =
            intent.hasExtra(EXTRA_MODE) || entryOf(intent) == "WatchLink"

        // The manifest's entry an intent came through, without its package.
        private fun entryOf(intent: Intent): String? =
            intent.component?.className?.substringAfterLast('.')

        // Whether intent came through the "Download video" entry.
        @JvmStatic
        fun isShareDownload(intent: Intent): Boolean =
            entryOf(intent) == "ShareDownload"

        // Where a notification's tap leads (Notices.tap()): what it tells of.
        const val EXTRA_PLACE = BuildConfig.OWL_EXTRA_PLACE
        val NOTICE_PLACES = listOf("downloads", "conversions", "player")

        // The place an entry opened with no file leads to (the manifest's
        // Gallery, PlayMusic and Files): "gallery", "music" or "files"; or a
        // notification's (NOTICE_PLACES); empty for any other intent.
        @JvmStatic
        fun placeOf(intent: Intent): String {
            if (intent.action != Intent.ACTION_MAIN) return ""
            intent.getStringExtra(EXTRA_PLACE)?.let { return if (it in NOTICE_PLACES) it else "" }
            val entry = entryOf(intent)
            return PLACES.firstOrNull { it.entry == entry }?.place ?: ""
        }

        // After "Download video": a word of what started, and the app it
        // came from back on screen; the download goes on in the background.
        @JvmStatic
        fun returnToSender(activity: Activity, message: String?) {
            activity.runOnUiThread {
                Toast.makeText(activity, message ?: "", Toast.LENGTH_SHORT).show()
                activity.moveTaskToBack(true)
            }
        }

        // Registered by OpenWith (src/openwith.cpp).
        @JvmStatic
        private external fun opened(uri: String?, title: String?, fromScript: Boolean)

        @JvmStatic
        private external fun shared(text: String?, download: Boolean)

        @JvmStatic
        private external fun fetch(link: String?, reduce: Boolean, postUrl: String, postSite: String, postId: String)

        @JvmStatic
        private external fun settingsAsked()

        @JvmStatic
        private external fun placeAsked(place: String)

        // The entries that lead to a place, as the icon's menu lists them,
        // the last first (each is pushed to its top).
        private val PLACES = listOf(
            Entry("Files", "files", R.string.activity_files),
            Entry("PlayMusic", "music", R.string.activity_play_music),
            Entry("Gallery", "gallery", R.string.activity_gallery),
        )
    }

    // entry: the manifest's alias; place: what placeOf and UiMain.qml's
    // showPlace call it.
    private class Entry(val entry: String, val place: String, val label: Int)

    // Qt's accessibility bridge kept on only with --a11y among the devArgs
    // extra (am start ... --es devArgs "--a11y"), in the debug app as in the
    // release one: optional in both since 2026-11-18 (the user's request).
    private fun accessibilityWanted(): Boolean =
        intent?.getStringExtra("devArgs")?.split(" ")?.contains("--a11y") == true

    // The system bars come back on their own when the window loses the
    // focus (a dialog, the shade): hidden again when it returns, if the
    // whole app is on the whole screen (FullScreen.kt).
    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) FullScreen.reapply(this)
        ScreenLight.focusChanged(this, hasFocus)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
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
                Os.setenv("QT_ANDROID_DISABLE_ACCESSIBILITY", "1", true)
            } catch (_: ErrnoException) {
                // Left on: the app works as before.
            }
        }
        super.onCreate(savedInstanceState)
        // The phone's volume keys set the media volume, the app's only one,
        // with nothing playing too (the user, 2026-12-23).
        volumeControlStream = AudioManager.STREAM_MUSIC
        // Off the main thread: two calls to the system while the app opens.
        thread(name = "share-targets") {
            publishShareTargets()
            publishEntries()
        }
        // The permissions (AppAccess.kt): the gallery's, then the rest.
        AppAccess.askAtStart(this)
    }

    override fun onStart() {
        super.onStart()
        PictureInPicture.activityStarted()
    }

    override fun onStop() {
        super.onStop()
        PictureInPicture.activityStopped()
    }

    override fun onPictureInPictureModeChanged(active: Boolean, newConfig: Configuration) {
        super.onPictureInPictureModeChanged(active, newConfig)
        PictureInPicture.modeChanged(this, active)
    }

    override fun onRequestPermissionsResult(
        requestCode: Int,
        permissions: Array<out String>,
        grantResults: IntArray,
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        // One question at a time: the others after the gallery's.
        AppAccess.answered(this, requestCode)
    }

    // "Play video" and "Download video" as share targets
    // (res/xml/shortcuts.xml): in the share sheet's first row, not among
    // every app that takes text.
    private fun publishShareTargets() {
        val icon = IconCompat.createWithResource(this, applicationInfo.icon)
        val open = Intent(Intent.ACTION_MAIN).setClass(this, PlayerActivity::class.java)
        try {
            ShortcutManagerCompat.pushDynamicShortcut(
                this,
                ShortcutInfoCompat.Builder(this, "share-play")
                    .setShortLabel(getString(R.string.link_watch))
                    .setIcon(icon)
                    .setIntent(open)
                    .setLongLived(true)
                    .setCategories(setOf(BuildConfig.OWL_CATEGORY_SHARE_PLAY))
                    .build(),
            )
            ShortcutManagerCompat.pushDynamicShortcut(
                this,
                ShortcutInfoCompat.Builder(this, "share-download")
                    .setShortLabel(getString(R.string.link_download))
                    .setIcon(icon)
                    .setIntent(open)
                    .setLongLived(true)
                    .setCategories(setOf(BuildConfig.OWL_CATEGORY_SHARE_DOWNLOAD))
                    .build(),
            )
        } catch (_: RuntimeException) {
            // A launcher's limit or a busy ShortcutManager: the share sheet
            // still lists the two entries among the others.
        }
    }

    // The gallery, the music and the files in the menu of the app's icon. Not
    // in res/xml/shortcuts.xml: an intent there names its package, and the
    // debug apps have others.
    private fun publishEntries() {
        val icon = IconCompat.createWithResource(this, applicationInfo.icon)
        val classes = PlayerActivity::class.java.name.substringBeforeLast('.')
        try {
            for (place in PLACES) {
                ShortcutManagerCompat.pushDynamicShortcut(
                    this,
                    ShortcutInfoCompat.Builder(this, "place-${place.place}")
                        .setShortLabel(getString(place.label))
                        .setIcon(icon)
                        .setIntent(Intent(Intent.ACTION_MAIN).setClassName(this, "$classes.${place.entry}"))
                        .build(),
                )
            }
        } catch (_: RuntimeException) {
            // As above: the entries still answer Android's own intents.
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        try {
            val data = intent.data
            when {
                intent.action == Intent.ACTION_VIEW && data != null -> {
                    val mode = viewMode(intent)
                    if (mode.isEmpty()) {
                        opened(data.toString(), titleOf(intent), saysWhich(intent))
                    } else {
                        fetch(
                            data.toString(),
                            mode == "reduce",
                            intent.getStringExtra(EXTRA_POST_URL) ?: "",
                            intent.getStringExtra(EXTRA_POST_SITE) ?: "",
                            intent.getStringExtra(EXTRA_POST_ID) ?: "",
                        )
                    }
                }
                intent.action == Intent.ACTION_SEND -> shared(sharedText(intent), isShareDownload(intent))
                // The system's App info.
                intent.action == Intent.ACTION_APPLICATION_PREFERENCES -> settingsAsked()
                placeOf(intent).isNotEmpty() -> placeAsked(placeOf(intent))
            }
        } catch (_: UnsatisfiedLinkError) {
            // Not registered yet (the QML hasn't loaded): the start intent's
            // reading picks it up.
        }
    }
}
