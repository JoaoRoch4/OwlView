// SPDX-License-Identifier: BSD-3-Clause
// Prioritize downloads: whether one more Python may open, from the free
// memory and what each kind weighs (the user, 2026-12-27: "calcula quanto de
// memória o app pode gastar… para determinar quantos processos vão abrir";
// "põe o teto de 6").
#include <QObject>
#include <QTest>

#include "jobs/priorityrule.h"

namespace {

using owl::jobs::mayOpen;
using owl::jobs::PythonKind;
using owl::jobs::RushSample;
using owl::jobs::Verdict;

constexpr qint64 kMb = 1LL << 20;

}  // namespace

class TestPriorityRule : public QObject {
  Q_OBJECT

 private slots:
  // Nothing measured yet: the first of a kind opens alone, whatever the
  // memory, to be measured.
  void firstOfKindOpensAlone() {
    const RushSample s{};
    QCOMPARE(mayOpen(s, PythonKind::kGalleryDl), Verdict::kOpen);
    QCOMPARE(mayOpen(s, PythonKind::kYtDlp), Verdict::kOpen);
  }

  void secondWaitsMeasure() {
    const RushSample s{.running = {1, 0}};
    QCOMPARE(mayOpen(s, PythonKind::kGalleryDl), Verdict::kWaitMeasure);
  }

  void capOfSix() {
    const RushSample s{.available = 100000 * kMb,
                       .weight = {50 * kMb, 50 * kMb},
                       .running = {4, 2}};
    QCOMPARE(mayOpen(s, PythonKind::kGalleryDl), Verdict::kWaitCap);
    QCOMPARE(mayOpen(s, PythonKind::kYtDlp), Verdict::kWaitCap);
  }

  // 2048 - 400 - 256 = 1392 MB free, against 180 MB a gallery-dl; with
  // 700 MB available, 44 MB.
  void memoryDecides() {
    RushSample s{.available = 2048 * kMb,
                 .threshold = 400 * kMb,
                 .weight = {180 * kMb, 0},
                 .running = {3, 0},
                 .young = {0, 0}};
    QCOMPARE(owl::jobs::freeBytes(s), 1392 * kMb);
    QCOMPARE(mayOpen(s, PythonKind::kGalleryDl), Verdict::kOpen);
    s.available = 700 * kMb;
    QCOMPARE(owl::jobs::freeBytes(s), 44 * kMb);
    QCOMPARE(mayOpen(s, PythonKind::kGalleryDl), Verdict::kWaitMemory);
  }

  // The ones not yet measured count their kind's weight against the free
  // memory: 1000 - 400 - 256 - 2 * 180 = -16 MB.
  void youngCountAgainst() {
    const RushSample s{.available = 1000 * kMb,
                       .threshold = 400 * kMb,
                       .weight = {180 * kMb, 0},
                       .running = {2, 0},
                       .young = {2, 0}};
    QCOMPARE(owl::jobs::freeBytes(s), -16 * kMb);
    QCOMPARE(mayOpen(s, PythonKind::kGalleryDl), Verdict::kWaitMemory);
  }

  // A kind not measured yet counts the heaviest kind's weight.
  void youngOfUnmeasuredKindCountsHeaviest() {
    const RushSample s{.available = 1000 * kMb,
                       .weight = {180 * kMb, 0},
                       .running = {1, 1},
                       .young = {0, 1}};
    QCOMPARE(owl::jobs::freeBytes(s), (1000 - 256 - 180) * kMb);
  }

  // 300 MB free: a gallery-dl (180 MB) opens, a yt-dlp (400 MB) waits.
  void mixedUsesOwnWeight() {
    const RushSample s{.available = 556 * kMb,
                       .weight = {180 * kMb, 400 * kMb},
                       .running = {1, 1}};
    QCOMPARE(owl::jobs::freeBytes(s), 300 * kMb);
    QCOMPARE(mayOpen(s, PythonKind::kGalleryDl), Verdict::kOpen);
    QCOMPARE(mayOpen(s, PythonKind::kYtDlp), Verdict::kWaitMemory);
  }
};

QTEST_GUILESS_MAIN(TestPriorityRule)
#include "tst_priorityrule.moc"
