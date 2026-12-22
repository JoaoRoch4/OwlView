// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_CORE_DEVICEINFO_H
#define OWL_CORE_DEVICEINFO_H

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QtTypes>

/**
 * @file
 * What the app runs on: the phone, its chip, memory, screen and GPU, and the
 * APIs they offer (the user, 2026-12-22: "faz log iniciar com todas as
 * informaçoes de hardware do celular e da api. e no camando info"). Every
 * run's log starts with it (AppLog::setHeader) and the command `info` says
 * it. Nothing here tells one phone from another of its model: no serial
 * number, no Android id, no account.
 */
namespace owl::core::deviceinfo {

/**
 * All of it, one "name: value" per line. Read anew each time (the free
 * memory changes), in some tens of ms: the log asks on its own thread.
 */
QStringList lines();

/**
 * What the GPU's driver says of itself, which only the render thread can
 * ask: kept for lines() from then on.
 */
void setGpu(const QStringList& lines);

/**
 * The CPU's cores by their top speed in kHz, the fastest first:
 * "4 × 2.40 GHz + 4 × 1.90 GHz". Empty for none.
 */
QString cores(const QList<qint64>& top_khz);

/** The instruction sets of a `/proc/cpuinfo` of ARM; empty without them. */
QString cpuFeatures(const QByteArray& cpuinfo);

}  // namespace owl::core::deviceinfo

#endif  // OWL_CORE_DEVICEINFO_H
