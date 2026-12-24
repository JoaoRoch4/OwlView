// SPDX-License-Identifier: BSD-3-Clause

#include "processor.h"

#include <libcpuid.h>
#include <sched.h>

#include <QFile>
#include <QIODevice>
#include <span>
#include <utility>

#include "applogcalls.h"
#include "pathaddresses.h"

namespace owl::core::processor {

namespace {

/** More cores than any phone has: where the search for them ends. */
constexpr int kMostCores = 64;

/**
 * Puts the calling thread back on the cores it could run on. libcpuid 0.8.2
 * saves them only after it moved the thread, and leaves it stuck on the last.
 */
class KeepAffinity {
 public:
  KeepAffinity() : known_(sched_getaffinity(0, sizeof(cores_), &cores_) == 0) {}
  ~KeepAffinity() {
    if (known_) sched_setaffinity(0, sizeof(cores_), &cores_);
  }
  KeepAffinity(const KeepAffinity&) = delete;
  KeepAffinity& operator=(const KeepAffinity&) = delete;

 private:
  cpu_set_t cores_{};
  bool known_;
};

/** What each core's registers said; libcpuid's array, freed with this. */
class RawCores {
 public:
  RawCores() : ok_(cpuid_get_all_raw_data(&raw_) == ERR_OK) {}
  ~RawCores() { cpuid_free_raw_data_array(&raw_); }
  RawCores(const RawCores&) = delete;
  RawCores& operator=(const RawCores&) = delete;

  bool ok() const { return ok_; }
  std::span<cpu_raw_data_t> all() { return {raw_.raw, raw_.num_raw}; }

 private:
  cpu_raw_data_array_t raw_{};
  bool ok_;
};

}  // namespace

QString names() {
  // Without the register's emulation (an old kernel), asking would be an
  // illegal instruction.
  if (cpuid_present() == 0) return {};
  const KeepAffinity keep;
  RawCores cores;
  if (!cores.ok()) {
    applog::info(applog::kDevice, "cpuid: {}", cpuid_error());
    return {};
  }
  // One by one, not by cpu_identify_all()'s types: it tells a phone's fast
  // cores from its slow ones only for the kinds it lists.
  QStringList names;
  for (cpu_raw_data_t& core : cores.all()) {
    cpu_id_t id{};
    if (cpu_identify(&core, &id) != ERR_OK) continue;
    const QString name = QString::fromLatin1(id.brand_str).simplified();
    if (!name.isEmpty()) names.append(name);
  }
  return countedByName(names);
}

QList<qint64> speedsNow() {
  QList<qint64> speeds;
  for (int core = 0; core < kMostCores; ++core) {
    QFile file(QStringLiteral(OWL_CPU_SPEED_NOW).arg(core));
    if (!file.open(QIODevice::ReadOnly)) continue;
    const qint64 khz = file.readAll().trimmed().toLongLong();
    if (khz > 0) speeds.append(khz);
  }
  return speeds;
}

QString countedByName(const QStringList& cores) {
  QStringList kinds = cores;
  kinds.removeDuplicates();
  QStringList parts;
  for (const QString& kind : std::as_const(kinds)) {
    parts.append(QStringLiteral("%1 × %2").arg(cores.count(kind)).arg(kind));
  }
  return parts.join(QStringLiteral(" + "));
}

}  // namespace owl::core::processor
