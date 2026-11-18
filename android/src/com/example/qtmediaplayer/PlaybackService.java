// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.media.MediaMetadata;
import android.media.session.MediaSession;
import android.media.session.PlaybackState;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import android.os.SystemClock;

// Playback in the background with its controls (the user's request,
// 2026-10-25: music was cut once the app left the screen, Android freezing
// or killing an app that holds no foreground service): while something is
// loaded, a foreground service of type mediaPlayback, a MediaSession
// (the notification's, the lock screen's and the headset's controls) and
// its MediaStyle notification with previous, play/pause and next. A partial
// wake lock while it plays. src/medianotification.cpp drives it through the
// static methods and hears the controls through command() and seekTo().
// It also holds Android's audio focus while something plays (the user's
// request of 2026-11-16: the app played on over another app's sound, and
// another app's went on over this one's): another app taking it pauses this
// one, until it gives it back after a call or a voice message.
public class PlaybackService extends Service {
    private static final String CHANNEL = "playback";
    private static final int NOTIFICATION = 3;
    // command(): what the controls ask of the player.
    static final int PLAY = 1, PAUSE = 2, NEXT = 3, PREVIOUS = 4, STOP = 5;

    private static MediaSession session;
    private static PowerManager.WakeLock wakeLock;
    private static String title = "";
    private static String artist = "";
    // The video's thumbnail (ThumbService's WebP), decoded once per file:
    // the session's art (the lock screen, the system's media panel) and the
    // notification's large icon. Null for none.
    private static String artPath = "";
    private static Bitmap art;
    private static boolean playing;
    // The service runs (in the foreground): an update is a notification.
    private static boolean running;
    private static AudioFocusRequest focusRequest;
    private static boolean hasFocus;
    // Paused by a passing loss of the focus (a call, a voice message): it
    // plays again when the focus comes back.
    private static boolean resumeOnGain;
    // Lost to another app, and the player hasn't said it paused yet: an
    // update that still says "playing" must not take the focus back.
    private static boolean lostFocus;

    // Registered by MediaNotification (src/medianotification.cpp).
    private static native void command(int what);
    private static native void seekTo(long positionMs);

    // command() and seekTo() exist only once Qt has loaded the app's library,
    // which the activity does. Android may start a process for this service
    // alone (a notification button after the app died, the app swiped away
    // from the recent apps): there they don't, and a call threw
    // UnsatisfiedLinkError and took the process down (seen 2026-11-18). False
    // when there is no player to tell.
    private static boolean send(int what) {
        try {
            command(what);
            return true;
        } catch (UnsatisfiedLinkError e) {
            return false;
        }
    }

    private static void sendSeek(long positionMs) {
        try {
            seekTo(positionMs);
        } catch (UnsatisfiedLinkError e) {
            // No player: nothing to seek.
        }
    }

    // What plays now; starts the service the first time (from the app on
    // screen, as Android asks of a foreground service).
    public static synchronized void show(Context context, String newTitle,
                                         String newArtist, String newArt,
                                         boolean isPlaying, long positionMs,
                                         long durationMs, float speed) {
        title = newTitle != null ? newTitle : "";
        artist = newArtist != null ? newArtist : "";
        String path = newArt != null ? newArt : "";
        if (!path.equals(artPath)) {
            artPath = path;
            // A file that can't be read leaves no picture, as before.
            art = path.isEmpty() ? null : BitmapFactory.decodeFile(path);
        }
        playing = isPlaying;
        MediaSession media = session(context);
        MediaMetadata.Builder metadata = new MediaMetadata.Builder()
                .putString(MediaMetadata.METADATA_KEY_TITLE, title)
                .putString(MediaMetadata.METADATA_KEY_ARTIST, artist)
                .putLong(MediaMetadata.METADATA_KEY_DURATION, durationMs);
        if (art != null) metadata.putBitmap(MediaMetadata.METADATA_KEY_ART, art);
        media.setMetadata(metadata.build());
        media.setPlaybackState(new PlaybackState.Builder()
                .setActions(PlaybackState.ACTION_PLAY
                        | PlaybackState.ACTION_PAUSE
                        | PlaybackState.ACTION_PLAY_PAUSE
                        | PlaybackState.ACTION_SKIP_TO_NEXT
                        | PlaybackState.ACTION_SKIP_TO_PREVIOUS
                        | PlaybackState.ACTION_SEEK_TO
                        | PlaybackState.ACTION_STOP)
                .setState(isPlaying ? PlaybackState.STATE_PLAYING
                                    : PlaybackState.STATE_PAUSED,
                          positionMs, isPlaying ? speed : 0f,
                          SystemClock.elapsedRealtime())
                .build());
        media.setActive(true);
        holdWakeLock(context, isPlaying);
        if (!isPlaying) {
            lostFocus = false;
        } else if (!lostFocus) {
            takeFocus(context);
        }
        if (running) {
            // From the background too (the next entry, the screen off):
            // Android refuses to start a foreground service from there.
            context.getSystemService(NotificationManager.class)
                   .notify(NOTIFICATION, build(context));
            return;
        }
        try {
            context.startForegroundService(
                    new Intent(context, PlaybackService.class));
        } catch (RuntimeException e) {
            // Not allowed from the background before it ever ran: the
            // notification alone, without the service's protection.
            context.getSystemService(NotificationManager.class)
                   .notify(NOTIFICATION, build(context));
        }
    }

    // Nothing loaded any more (the player's X): service, session and
    // notification go.
    public static synchronized void hide(Context context) {
        holdWakeLock(context, false);
        dropFocus(context);
        if (session != null) {
            session.setActive(false);
            session.release();
            session = null;
        }
        context.stopService(new Intent(context, PlaybackService.class));
        context.getSystemService(NotificationManager.class)
               .cancel(NOTIFICATION);
    }

    // Asked as it starts playing: the other apps pause (or lower their
    // sound, Android's choice for a short one). Refused (a call going on):
    // this one pauses.
    private static void takeFocus(Context context) {
        if (hasFocus) return;
        resumeOnGain = false;
        AudioManager audio = context.getSystemService(AudioManager.class);
        if (focusRequest == null) {
            focusRequest = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                    .setAudioAttributes(new AudioAttributes.Builder()
                            .setUsage(AudioAttributes.USAGE_MEDIA)
                            .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE)
                            .build())
                    .setOnAudioFocusChangeListener(PlaybackService::focusChanged,
                            new Handler(Looper.getMainLooper()))
                    .build();
        }
        hasFocus = audio.requestAudioFocus(focusRequest)
                == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        if (!hasFocus) send(PAUSE);
    }

    // Nothing loaded any more: the focus goes back.
    private static void dropFocus(Context context) {
        resumeOnGain = false;
        lostFocus = false;
        if (!hasFocus || focusRequest == null) return;
        hasFocus = false;
        context.getSystemService(AudioManager.class)
               .abandonAudioFocusRequest(focusRequest);
    }

    // Another app took the focus (for good: it plays now; for a while: a
    // call, a voice message) or gave it back. A short sound that only asks
    // the others to lower theirs is left to Android, which lowers this one.
    private static synchronized void focusChanged(int change) {
        switch (change) {
            case AudioManager.AUDIOFOCUS_LOSS:
                hasFocus = false;
                resumeOnGain = false;
                lostFocus = playing;
                if (playing) send(PAUSE);
                break;
            case AudioManager.AUDIOFOCUS_LOSS_TRANSIENT:
                hasFocus = false;
                resumeOnGain = playing;
                lostFocus = playing;
                if (playing) send(PAUSE);
                break;
            case AudioManager.AUDIOFOCUS_GAIN:
                hasFocus = true;
                if (resumeOnGain) send(PLAY);
                resumeOnGain = false;
                break;
            default:
                break;
        }
    }

    private static MediaSession session(Context context) {
        if (session != null) {
            return session;
        }
        session = new MediaSession(context.getApplicationContext(),
                                   "qtmediaplayer");
        // The controls arrive on Android's main thread; the C++ side posts
        // them to Qt's.
        session.setCallback(new MediaSession.Callback() {
            @Override public void onPlay() { send(PLAY); }
            @Override public void onPause() { send(PAUSE); }
            @Override public void onSkipToNext() { send(NEXT); }
            @Override public void onSkipToPrevious() { send(PREVIOUS); }
            @Override public void onStop() { send(STOP); }
            @Override public void onSeekTo(long position) { sendSeek(position); }
        }, new Handler(Looper.getMainLooper()));
        Intent open = context.getPackageManager()
                .getLaunchIntentForPackage(context.getPackageName());
        session.setSessionActivity(PendingIntent.getActivity(
                context, 0, open, PendingIntent.FLAG_IMMUTABLE));
        return session;
    }

    private static void holdWakeLock(Context context, boolean hold) {
        if (hold && wakeLock == null) {
            PowerManager power = context.getSystemService(PowerManager.class);
            wakeLock = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK,
                                         "qtmediaplayer:playback");
            wakeLock.acquire();
        } else if (!hold && wakeLock != null) {
            if (wakeLock.isHeld()) {
                wakeLock.release();
            }
            wakeLock = null;
        }
    }

    private static Notification build(Context context) {
        NotificationManager manager =
                context.getSystemService(NotificationManager.class);
        if (manager.getNotificationChannel(CHANNEL) == null) {
            manager.createNotificationChannel(new NotificationChannel(
                    CHANNEL, "Playback", NotificationManager.IMPORTANCE_LOW));
        }
        Intent open = context.getPackageManager()
                .getLaunchIntentForPackage(context.getPackageName());
        PendingIntent tap = PendingIntent.getActivity(
                context, 0, open, PendingIntent.FLAG_IMMUTABLE);
        Notification.Action previous = new Notification.Action.Builder(
                android.graphics.drawable.Icon.createWithResource(
                        context, android.R.drawable.ic_media_previous),
                "Previous", pending(context, PREVIOUS)).build();
        Notification.Action toggle = new Notification.Action.Builder(
                android.graphics.drawable.Icon.createWithResource(
                        context, playing ? android.R.drawable.ic_media_pause
                                         : android.R.drawable.ic_media_play),
                playing ? "Pause" : "Play",
                pending(context, playing ? PAUSE : PLAY)).build();
        Notification.Action next = new Notification.Action.Builder(
                android.graphics.drawable.Icon.createWithResource(
                        context, android.R.drawable.ic_media_next),
                "Next", pending(context, NEXT)).build();
        Notification.Builder builder = new Notification.Builder(context, CHANNEL)
                .setSmallIcon(android.R.drawable.ic_media_play)
                .setContentTitle(title)
                .setContentText(artist)
                .setLargeIcon(art)
                .setContentIntent(tap)
                .setOngoing(playing)
                .setOnlyAlertOnce(true)
                .setVisibility(Notification.VISIBILITY_PUBLIC)
                .addAction(previous)
                .addAction(toggle)
                .addAction(next)
                .setStyle(new Notification.MediaStyle()
                        .setShowActionsInCompactView(0, 1, 2)
                        .setMediaSession(session(context).getSessionToken()));
        return builder.build();
    }

    // A notification button: the same command as the session's, through
    // onStartCommand.
    private static PendingIntent pending(Context context, int what) {
        Intent intent = new Intent(context, PlaybackService.class)
                .putExtra("command", what);
        return PendingIntent.getService(
                context, what, intent,
                PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        int what = intent != null ? intent.getIntExtra("command", 0) : 0;
        // A notification button. With no player in this process, nothing
        // plays: the service goes, its notification with it, instead of
        // coming back to the foreground for a player that isn't there.
        if (what != 0 && !send(what)) {
            running = false;
            stopSelf();
            return START_NOT_STICKY;
        }
        startForeground(NOTIFICATION, build(this),
                        ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
        running = true;
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy() {
        running = false;
        super.onDestroy();
    }

    @Override
    public void onTaskRemoved(Intent rootIntent) {
        // The app swiped away from the recent apps: the music stops with it.
        send(STOP);
        stopSelf();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
