// SPDX-License-Identifier: BSD-3-Clause

#ifndef FRAMEPACING_H
#define FRAMEPACING_H

#include <QList>
#include <QtTypes>

/**
 * @file
 * The numbers the app hands Android about its frames (the user's requests of
 * 2026-11-16: a little more performance, and a video in step with the
 * screen while the interface keeps the phone's own rate): the work a frame
 * may take, for the performance hint session (FrameHint), and the screen's
 * rate (ScreenRate). No rate is written here: the display's modes and the
 * video's rate come from the phone and the file.
 */
namespace owl::media::playback::framepacing {

/** One refresh of a screen at refresh_hz, in ns; 60 Hz's when unknown. */
qint64 frameBudgetNs(double refresh_hz);

/**
 * How many refreshes of a screen at refresh_hz each frame of a video at fps
 * shows for, when that is a whole number (3 for 30 fps at 90 Hz); 0 when it
 * isn't, or either rate isn't a real one (the Info card).
 */
int refreshesPerFrame(double refresh_hz, double fps);

/**
 * The highest of rates (the display's modes) that is a whole multiple of
 * fps, so every frame of the video shows for the same number of refreshes;
 * 0 (no preference) when none is, without modes, or without a real rate
 * (unknown, or a broken file's timebase taken for one, above 240).
 */
double refreshRateFor(double fps, const QList<double>& rates);

/**
 * The rate to ask of the screen (0: none, the phone's own, as for the
 * interface): a thumbnail's preview playing at preview_fps first, else the
 * video playing at video_fps while it is alone on screen (video_alone: full
 * screen, nothing of the interface over it).
 */
double screenRateFor(double video_fps, bool video_alone, double preview_fps,
                     const QList<double>& rates);

/**
 * Whether a video of video_aspect (width / height) fills a screen of
 * screen_aspect in full screen, cropping the little that doesn't fit: when
 * their shapes differ by 12 % at most (2560x1080 on a 1604x720 screen
 * loses 6 % of its width), as against bars the whole length of the screen.
 * False for an unknown shape.
 */
bool cropsToFill(double video_aspect, double screen_aspect);

/**
 * How full screen fills the screen (Preferences::fullScreenFill, the user's
 * choice of 2026-11-25): the whole video, never cropped; the rule above; or
 * always filled, cropping what doesn't fit.
 */
enum class FillMode { kWhole, kNearShape, kAlways };
bool cropsToFill(double video_aspect, double screen_aspect, FillMode mode);

}  // namespace owl::media::playback::framepacing

#endif  // FRAMEPACING_H
