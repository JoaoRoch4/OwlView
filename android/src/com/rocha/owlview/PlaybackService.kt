// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Notification
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.graphics.Bitmap
import android.graphics.ImageDecoder
import android.graphics.drawable.Icon
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.media.MediaMetadata
import android.media.session.MediaSession
import android.media.session.PlaybackState
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.PowerManager
import android.os.SystemClock
import java.io.IOException
import java.nio.ByteBuffer
import java.util.concurrent.ConcurrentHashMap

// Playback in the background with its controls (the user's request,
// 2026-10-25: music was cut once the app left the screen, Android freezing
// or killing an app that holds no foreground service): while something is
// loaded, a foreground service of type mediaPlayback, a MediaSession
// (the notification's, the lock screen's and the headset's controls) and
// its MediaStyle notification with previous, play/pause and next. A partial
// wake lock while it plays. src/medianotification.cpp drives it through the
// companion's @JvmStatic show() and hide(), static methods of
// PlaybackService, and hears the controls through command() and seekTo(),
// which it registers on this class.
// It also holds Android's audio focus while something plays (the user's
// request of 2026-11-16: the app played on over another app's sound, and
// another app's went on over this one's): another app taking it pauses this
// one, until it gives it back after a call or a voice message.
class PlaybackService : Service() {
    companion object {
        private const val CHANNEL = "playback"
        private const val NOTIFICATION = 3

        // The art's longest side, in dp: what a MediaSession keeps of it
        // (config_mediaMetadataBitmapMaxSize). It scales a larger one down
        // again each time it gets it.
        private const val ART_DP = 320

        // command(): what the controls ask of the player
        // (src/medianotification.cpp's kPlay…).
        const val PLAY = 1
        const val PAUSE = 2
        const val NEXT = 3
        const val PREVIOUS = 4
        const val STOP = 5

        // show(), hide() and focusChanged() change the state below from
        // Qt's thread and Android's main thread: one lock for the three.
        private val lock = Any()

        private var session: MediaSession? = null
        private var wakeLock: PowerManager.WakeLock? = null
        private var title = ""
        private var artist = ""

        // The video's thumbnail (ThumbService's page as PNG, made in memory),
        // decoded once per picture: the session's art (the lock screen, the
        // system's media panel) and the notification's large icon. Null for
        // none.
        private var artBytes = ByteArray(0)
        private var art: Bitmap? = null

        // What the session was told last: a pause or a seek changes its
        // state alone, and the metadata carries the whole picture.
        private data class Told(val title: String, val artist: String, val durationMs: Long, val art: Bitmap?)

        private var told: Told? = null

        // The buttons' intents, by command.
        private val buttons = ConcurrentHashMap<Int, PendingIntent>()
        private var playing = false

        // The service runs (in the foreground): an update is a notification.
        private var running = false
        private var focusRequest: AudioFocusRequest? = null
        private var hasFocus = false

        // Paused by a passing loss of the focus (a call, a voice message):
        // it plays again when the focus comes back.
        private var resumeOnGain = false

        // Lost to another app, and the player hasn't said it paused yet: an
        // update that still says "playing" must not take the focus back.
        private var lostFocus = false

        // Registered by MediaNotification (src/medianotification.cpp).
        @JvmStatic
        private external fun command(what: Int)

        @JvmStatic
        private external fun seekTo(positionMs: Long)

        // command() and seekTo() exist only once Qt has loaded the app's
        // library, which the activity does. Android may start a process for
        // this service alone (a notification button after the app died, the
        // app swiped away from the recent apps): there they don't, and a call
        // threw UnsatisfiedLinkError and took the process down (seen
        // 2026-11-18). False when there is no player to tell.
        private fun send(what: Int): Boolean =
            try {
                command(what)
                true
            } catch (_: UnsatisfiedLinkError) {
                false
            }

        private fun sendSeek(positionMs: Long) {
            try {
                seekTo(positionMs)
            } catch (_: UnsatisfiedLinkError) {
                // No player: nothing to seek.
            }
        }

        // What plays now; starts the service the first time (from the app
        // on screen, as Android asks of a foreground service).
        @JvmStatic
        fun show(
            context: Context,
            newTitle: String?,
            newArtist: String?,
            newArt: ByteArray?,
            isPlaying: Boolean,
            positionMs: Long,
            durationMs: Long,
            speed: Float,
        ) {
            synchronized(lock) { showLocked(context, newTitle, newArtist, newArt, isPlaying, positionMs, durationMs, speed) }
        }

        private fun showLocked(
            context: Context,
            newTitle: String?,
            newArtist: String?,
            newArt: ByteArray?,
            isPlaying: Boolean,
            positionMs: Long,
            durationMs: Long,
            speed: Float,
        ) {
            title = newTitle ?: ""
            artist = newArtist ?: ""
            val bytes = newArt ?: ByteArray(0)
            if (!bytes.contentEquals(artBytes)) {
                artBytes = bytes
                art = decode(context, bytes)
            }
            playing = isPlaying
            val media = session(context)
            val now = Told(title, artist, durationMs, art)
            if (now != told) {
                val metadata = MediaMetadata.Builder()
                    .putString(MediaMetadata.METADATA_KEY_TITLE, title)
                    .putString(MediaMetadata.METADATA_KEY_ARTIST, artist)
                    .putLong(MediaMetadata.METADATA_KEY_DURATION, durationMs)
                art?.let { metadata.putBitmap(MediaMetadata.METADATA_KEY_ART, it) }
                media.setMetadata(metadata.build())
                told = now
            }
            media.setPlaybackState(
                PlaybackState.Builder()
                    .setActions(
                        PlaybackState.ACTION_PLAY or
                            PlaybackState.ACTION_PAUSE or
                            PlaybackState.ACTION_PLAY_PAUSE or
                            PlaybackState.ACTION_SKIP_TO_NEXT or
                            PlaybackState.ACTION_SKIP_TO_PREVIOUS or
                            PlaybackState.ACTION_SEEK_TO or
                            PlaybackState.ACTION_STOP,
                    )
                    .setState(
                        if (isPlaying) PlaybackState.STATE_PLAYING else PlaybackState.STATE_PAUSED,
                        positionMs,
                        if (isPlaying) speed else 0f,
                        SystemClock.elapsedRealtime(),
                    )
                    .build(),
            )
            media.isActive = true
            holdWakeLock(context, isPlaying)
            if (!isPlaying) {
                lostFocus = false
            } else if (!lostFocus) {
                takeFocus(context)
            }
            val notifications = context.getSystemService(NotificationManager::class.java)
            if (running) {
                // From the background too (the next entry, the screen off):
                // Android refuses to start a foreground service from there.
                notifications?.notify(NOTIFICATION, build(context))
                return
            }
            try {
                context.startForegroundService(Intent(context, PlaybackService::class.java))
            } catch (_: RuntimeException) {
                // Not allowed from the background before it ever ran: the
                // notification alone, without the service's protection.
                notifications?.notify(NOTIFICATION, build(context))
            }
        }

        // The picture, no larger than ART_DP; none when it doesn't decode.
        private fun decode(context: Context, bytes: ByteArray): Bitmap? {
            if (bytes.isEmpty()) return null
            val most = ART_DP * context.resources.displayMetrics.density
            return try {
                ImageDecoder.decodeBitmap(ImageDecoder.createSource(ByteBuffer.wrap(bytes))) { decoder, info, _ ->
                    // In memory, not on the GPU: it goes to other processes.
                    decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
                    val scale = most / maxOf(info.size.width, info.size.height)
                    if (scale < 1f) {
                        decoder.setTargetSize(
                            maxOf(1, (info.size.width * scale).toInt()),
                            maxOf(1, (info.size.height * scale).toInt()),
                        )
                    }
                }
            } catch (_: IOException) {
                null
            }
        }

        // Nothing loaded any more (the player's X): service, session and
        // notification go.
        @JvmStatic
        fun hide(context: Context) {
            synchronized(lock) {
                holdWakeLock(context, false)
                dropFocus(context)
                session?.let {
                    it.isActive = false
                    it.release()
                }
                session = null
                told = null
                context.stopService(Intent(context, PlaybackService::class.java))
                context.getSystemService(NotificationManager::class.java)?.cancel(NOTIFICATION)
            }
        }

        // Asked as it starts playing: the other apps pause (or lower their
        // sound, Android's choice for a short one). Refused (a call going
        // on): this one pauses.
        private fun takeFocus(context: Context) {
            if (hasFocus) return
            resumeOnGain = false
            val audio = context.getSystemService(AudioManager::class.java) ?: return
            val request = focusRequest
                ?: AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                    .setAudioAttributes(
                        AudioAttributes.Builder()
                            .setUsage(AudioAttributes.USAGE_MEDIA)
                            .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE)
                            .build(),
                    )
                    .setOnAudioFocusChangeListener(
                        { change -> focusChanged(change) },
                        Handler(Looper.getMainLooper()),
                    )
                    .build()
                    .also { focusRequest = it }
            hasFocus = audio.requestAudioFocus(request) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED
            if (!hasFocus) send(PAUSE)
        }

        // Nothing loaded any more: the focus goes back.
        private fun dropFocus(context: Context) {
            resumeOnGain = false
            lostFocus = false
            val request = focusRequest
            if (!hasFocus || request == null) return
            hasFocus = false
            context.getSystemService(AudioManager::class.java)?.abandonAudioFocusRequest(request)
        }

        // Another app took the focus (for good: it plays now; for a while: a
        // call, a voice message) or gave it back. A short sound that only
        // asks the others to lower theirs is left to Android, which lowers
        // this one.
        private fun focusChanged(change: Int) {
            synchronized(lock) { focusChangedLocked(change) }
        }

        private fun focusChangedLocked(change: Int) {
            when (change) {
                AudioManager.AUDIOFOCUS_LOSS -> {
                    hasFocus = false
                    resumeOnGain = false
                    lostFocus = playing
                    if (playing) send(PAUSE)
                }
                AudioManager.AUDIOFOCUS_LOSS_TRANSIENT -> {
                    hasFocus = false
                    resumeOnGain = playing
                    lostFocus = playing
                    if (playing) send(PAUSE)
                }
                AudioManager.AUDIOFOCUS_GAIN -> {
                    hasFocus = true
                    if (resumeOnGain) send(PLAY)
                    resumeOnGain = false
                }
                else -> {}
            }
        }

        private fun session(context: Context): MediaSession {
            session?.let { return it }
            val created = MediaSession(context.applicationContext, "qtmediaplayer")
            // The controls arrive on Android's main thread; the C++ side
            // posts them to Qt's.
            created.setCallback(
                object : MediaSession.Callback() {
                    override fun onPlay() {
                        send(PLAY)
                    }

                    override fun onPause() {
                        send(PAUSE)
                    }

                    override fun onSkipToNext() {
                        send(NEXT)
                    }

                    override fun onSkipToPrevious() {
                        send(PREVIOUS)
                    }

                    override fun onStop() {
                        send(STOP)
                    }

                    override fun onSeekTo(position: Long) {
                        sendSeek(position)
                    }
                },
                Handler(Looper.getMainLooper()),
            )
            Notices.tap(context)?.let(created::setSessionActivity)
            session = created
            return created
        }

        private fun holdWakeLock(context: Context, hold: Boolean) {
            val held = wakeLock
            if (hold && held == null) {
                wakeLock = context.getSystemService(PowerManager::class.java)
                    ?.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "qtmediaplayer:playback")
                    ?.apply { acquire() }
            } else if (!hold && held != null) {
                if (held.isHeld) held.release()
                wakeLock = null
            }
        }

        private fun action(context: Context, icon: Int, label: String, what: Int): Notification.Action =
            Notification.Action.Builder(Icon.createWithResource(context, icon), label, pending(context, what))
                .build()

        private fun build(context: Context): Notification {
            val previous = action(context, android.R.drawable.ic_media_previous, "Previous", PREVIOUS)
            val toggle =
                if (playing) {
                    action(context, android.R.drawable.ic_media_pause, "Pause", PAUSE)
                } else {
                    action(context, android.R.drawable.ic_media_play, "Play", PLAY)
                }
            val next = action(context, android.R.drawable.ic_media_next, "Next", NEXT)
            return Notification.Builder(context, Notices.channel(context, CHANNEL, "Playback"))
                .setSmallIcon(android.R.drawable.ic_media_play)
                .setContentTitle(title)
                .setContentText(artist)
                .setLargeIcon(art)
                .setContentIntent(Notices.tap(context))
                .setOngoing(playing)
                .setOnlyAlertOnce(true)
                .setVisibility(Notification.VISIBILITY_PUBLIC)
                .addAction(previous)
                .addAction(toggle)
                .addAction(next)
                .setStyle(
                    Notification.MediaStyle()
                        .setShowActionsInCompactView(0, 1, 2)
                        .setMediaSession(session(context).sessionToken),
                )
                .build()
        }

        // A notification button: the same command as the session's, through
        // onStartCommand.
        private fun pending(context: Context, what: Int): PendingIntent =
            buttons.getOrPut(what) {
                PendingIntent.getService(
                    context,
                    what,
                    Intent(context, PlaybackService::class.java).putExtra("command", what),
                    PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
                )
            }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val what = intent?.getIntExtra("command", 0) ?: 0
        // A notification button. With no player in this process, nothing
        // plays: the service goes, its notification with it, instead of
        // coming back to the foreground for a player that isn't there.
        if (what != 0 && !send(what)) {
            running = false
            stopSelf()
            return START_NOT_STICKY
        }
        startForeground(NOTIFICATION, build(this), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK)
        running = true
        return START_NOT_STICKY
    }

    override fun onDestroy() {
        running = false
        super.onDestroy()
    }

    override fun onTaskRemoved(rootIntent: Intent?) {
        // The app swiped away from the recent apps: the music stops with it.
        send(STOP)
        stopSelf()
    }

    override fun onBind(intent: Intent?): IBinder? = null
}
