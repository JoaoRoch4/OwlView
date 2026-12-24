// SPDX-License-Identifier: BSD-3-Clause

#ifndef PROCESSOR_H
#define PROCESSOR_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QtTypes>

/**
 * @file
 * The phone's processor: what its cores are, by libcpuid (vcpkg's cpuid; the
 * user, 2026-12-24: "Baixa o CPU-ID pelo vcpackage"), and how fast each runs.
 * On ARM libcpuid reads each core's identification register, which Linux
 * answers an app for; it says no speed there, so that comes from the kernel's
 * files. Never on the GUI thread: they are files, and naming the cores moves
 * the calling thread from one to the next.
 */
namespace owl::core::processor {

/**
 * The cores by kind, "4 × Kryo-V2 + 4 × Cortex-A53"; empty when the processor
 * doesn't say. The calling thread visits every core it may run on, about a
 * millisecond, and may run on the same ones after.
 */
QString names();

/** Each core's speed now, in kHz, by its number; one that is off is left out.
 */
QList<qint64> speedsNow();

/** Cores named one by one, counted by name, in the order they appear. */
QString countedByName(const QStringList& cores);

}  // namespace owl::core::processor

#endif  // PROCESSOR_H
