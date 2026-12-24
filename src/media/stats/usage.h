// SPDX-License-Identifier: BSD-3-Clause

#ifndef USAGE_H
#define USAGE_H

#include <QByteArray>
#include <QList>
#include <QtTypes>
#include <optional>

#include "powerstate.h"

/**
 * @file
 * What the app and the phone are using now, for the video's statistics (the
 * user, 2026-12-24: "mostra todos os status do celular"). Android lets an app
 * read its own share of the CPU, not the whole phone's nor the GPU's load.
 * readUsage() asks the kernel and Android: on the statistics' own thread.
 */
namespace owl::media::stats {

struct Usage {
  qint64 at_ns = 0;    /**< When, on a steady clock. */
  qint64 cpu_ns = 0;   /**< The CPU time the app took since it started. */
  int cores = 1;       /**< How many cores could have given it. */
  qint64 resident = 0; /**< The app's memory, in bytes; 0 when unknown. */
  qint64 free = 0;     /**< The phone's memory an app could still get. */
  qint64 total = 0;    /**< The phone's memory; 0 when unknown. */
  QList<qint64> khz;   /**< Each core's speed; empty when unknown. */
  std::optional<owl::android::app::Battery> battery;
};

/** All of it, now. */
Usage readUsage();
/** The statistics' clock, in ns: steady, any thread's. */
qint64 steadyNow();

/**
 * How much of the whole processor the app took between two readings, 0 to 1;
 * nothing when no time went by.
 */
std::optional<double> cpuShare(const Usage& before, const Usage& now);

/** A figure of `/proc/meminfo` in bytes, by its name; 0 without it. */
qint64 memoryFigure(const QByteArray& meminfo, const QByteArray& name);

}  // namespace owl::media::stats

#endif  // USAGE_H
