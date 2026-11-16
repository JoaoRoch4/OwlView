// SPDX-License-Identifier: BSD-3-Clause

#ifndef FRAMEPACING_H
#define FRAMEPACING_H

#include <QList>
#include <QtTypes>

// The numbers the app hands Android about its frames (the user's requests of
// 2026-11-16: a little more performance, and a video in step with the
// screen while the interface keeps the phone's own rate): the work a frame
// may take, for the performance hint session (FrameHint), and the screen's
// rate (ScreenRate). No rate is written here: the display's modes and the
// video's rate come from the phone and the file.
namespace framepacing {

// One refresh of a screen at refresh_hz, in ns; 60 Hz's when unknown.
qint64 frameBudgetNs(double refresh_hz);

// The highest of rates (the display's modes) that is a whole multiple of
// fps, so every frame of the video shows for the same number of refreshes;
// 0 (no preference) when none is, without modes, or without a real rate
// (unknown, or a broken file's timebase taken for one, above 240).
double refreshRateFor(double fps, const QList<double>& rates);

// The rate to ask of the screen (0: none, the phone's own, as for the
// interface): a thumbnail's preview playing at preview_fps first, else the
// video playing at video_fps while it is alone on screen (video_alone: full
// screen, nothing of the interface over it).
double screenRateFor(double video_fps, bool video_alone, double preview_fps,
                     const QList<double>& rates);

}  // namespace framepacing

#endif  // FRAMEPACING_H
