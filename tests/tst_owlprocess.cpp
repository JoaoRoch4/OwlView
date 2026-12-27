// SPDX-License-Identifier: BSD-3-Clause
// owl::async::process (owl-stl's include/owl/async/process.h): a program
// opened by posix_spawn in a process group of its own, its output read line
// by line, the whole group killed on a cancel, and the group's memory read
// from /proc (the user, 2026-12-27: "e queria na stl a biblioteca de criar
// processos"; "a e b em owl::async::process"). The OwlView opens gallery-dl
// and yt-dlp with it.
#include <owl/async/process.h>

#include <QElapsedTimer>
#include <QObject>
#include <QTest>
#include <algorithm>
#include <csignal>
#include <cstdint>
#include <future>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class TestOwlProcess : public QObject {
  Q_OBJECT

 private slots:
  // The text: lines, memory and group.

  void splitsOnNewline() {
    std::vector<std::string> got;
    owl::async::line_splitter split;
    split.feed("a\nb", [&](std::string_view l) { got.emplace_back(l); });
    split.feed("c\n", [&](std::string_view l) { got.emplace_back(l); });
    split.finish([&](std::string_view l) { got.emplace_back(l); });
    QCOMPARE(got, (std::vector<std::string>{"a", "bc"}));
  }

  // yt-dlp writes its progress with \r alone: each is a line.
  void splitsOnCarriageReturn() {
    std::vector<std::string> got;
    owl::async::line_splitter split;
    split.feed("[download]  10.0%\r[download]  20.0%\r\nend",
               [&](std::string_view l) { got.emplace_back(l); });
    split.finish([&](std::string_view l) { got.emplace_back(l); });
    QCOMPARE(got, (std::vector<std::string>{"[download]  10.0%",
                                            "[download]  20.0%", "end"}));
  }

  void statusMemory() {
    QCOMPARE(
        owl::async::status_memory_bytes(
            "Name:\tpython\nRssAnon:\t  180224 kB\nVmSwap:\t    2048 kB\n"),
        std::int64_t{(180224 + 2048) * 1024});
    QCOMPARE(owl::async::status_memory_bytes("Name:\tx\n"), std::int64_t{0});
  }

  // A process's name may hold spaces and parentheses: the group is read
  // after the last ')'.
  void statGroupWithParenthesisInName() {
    QCOMPARE(owl::async::stat_process_group(
                 "4242 (py (thon) x) S 1 4240 4240 0 -1 4194560"),
             std::optional<int>{4240});
    QCOMPARE(owl::async::stat_process_group("garbage"), std::optional<int>{});
  }

  // Opening, waiting and cancelling.

  void runsAndSplitsStreams() {
    std::vector<std::pair<owl::async::stream, std::string>> got;
    const auto r = owl::async::run_process(
        {.name = "sh",
         .program = "sh",
         .args = {"-c", "echo out1; echo err1 >&2; printf 'p\\rq\\n'; exit 3"}},
        [&](owl::async::stream s, std::string_view l) {
          got.emplace_back(s, l);
        });
    QCOMPARE(r.exit_code, 3);
    QCOMPARE(r.out, std::string("out1\np\nq"));
    QCOMPARE(r.err, std::string("err1"));
    QCOMPARE(std::ranges::count(
                 got, std::pair{owl::async::stream::err, std::string("err1")}),
             1);
  }

  void mergesErr() {
    const auto r =
        owl::async::run_process({.name = "sh",
                                 .program = "sh",
                                 .args = {"-c", "echo a; echo b >&2"},
                                 .merge_err = true});
    QCOMPARE(r.out, std::string("a\nb"));
    QVERIFY(r.err.empty());
  }

  // The child gets the app's environment, with what env names put over it
  // (Java's ProcessBuilder.environment() did the same); clear_env starts it
  // empty.
  void inheritsAndOverrides() {
    qputenv("OWL_KEPT", "kept");
    qputenv("OWL_X", "old");
    const auto r =
        owl::async::run_process({.name = "sh",
                                 .program = "/bin/sh",
                                 .args = {"-c", "echo \"$OWL_KEPT $OWL_X\""},
                                 .env = {"OWL_X=42"}});
    QCOMPARE(r.out, std::string("kept 42"));
    const auto clear =
        owl::async::run_process({.name = "sh",
                                 .program = "/bin/sh",
                                 .args = {"-c", "echo \"[$OWL_KEPT]\""},
                                 .env = {"PATH=/usr/bin:/bin"},
                                 .clear_env = true});
    QCOMPARE(clear.out, std::string("[]"));
  }

  void spawnErrorIsReported() {
    const auto r =
        owl::async::run_process({.name = "x", .program = "/nonexistent/owl-x"});
    QVERIFY(!r.spawn_error.empty() || r.exit_code == 127);
  }

  // sh opens sleep, which inherits stdout: unless the whole group dies, the
  // pipe stays open and run_process never returns (yt-dlp's QuickJS is such
  // a grandchild).
  void cancelKillsGrandchild() {
    QElapsedTimer took;
    took.start();
    auto future = std::async(std::launch::async, [] {
      return owl::async::run_process({.id = "t1",
                                      .name = "sh",
                                      .program = "sh",
                                      .args = {"-c", "sleep 30 & sleep 30"}});
    });
    QTest::qWait(300);
    owl::async::cancel_process("t1");
    const auto r = future.get();
    QVERIFY(r.cancelled);
    QCOMPARE(r.signal, SIGKILL);
    QVERIFY(took.elapsed() < 5000);
  }

  void cancelBeforeStart() {
    owl::async::cancel_process("t2");
    const auto r = owl::async::run_process({.id = "t2",
                                            .name = "sh",
                                            .program = "sh",
                                            .args = {"-c", "echo ran"}});
    QVERIFY(r.cancelled);
    QVERIFY(r.out.empty());
  }

  // A cancel with nothing alive is kept for the next run of that id: the
  // caller cancels once per run.
  void cancelAfterEndIsHarmless() {
    QCOMPARE(owl::async::run_process({.id = "t3",
                                      .name = "sh",
                                      .program = "sh",
                                      .args = {"-c", "exit 0"}})
                 .exit_code,
             0);
    owl::async::cancel_process("t3");  // Kept for a next run "t3".
    QVERIFY(owl::async::run_process({.id = "t3",
                                     .name = "sh",
                                     .program = "sh",
                                     .args = {"-c", "exit 0"}})
                .cancelled);
  }

  // The registry and the group's memory.

  void listsWhileAlive() {
    auto future = std::async(std::launch::async, [] {
      return owl::async::run_process({.id = "t4",
                                      .name = "gallery-dl",
                                      .program = "sh",
                                      .args = {"-c", "sleep 30 & sleep 30"}});
    });
    const auto isMine = [](const owl::async::process_info& p) {
      return p.id == "t4";
    };
    QTRY_VERIFY(std::ranges::any_of(owl::async::processes(), isMine));
    const auto all = owl::async::processes();
    const auto mine = std::ranges::find_if(all, isMine);
    QVERIFY(mine != all.end());
    QCOMPARE(mine->name, std::string("gallery-dl"));
    QVERIFY(mine->pid > 0);
    QVERIFY(mine->memory_bytes > 0);
    owl::async::cancel_process("t4");
    future.get();
    QVERIFY(std::ranges::none_of(owl::async::processes(), isMine));
  }

  // A process may end while its /proc is read: nothing throws.
  void processesSurvivesVanishedPid() {
    for (int i = 0; i < 50; ++i) {
      auto f = std::async(std::launch::async, [] {
        return owl::async::run_process(
            {.name = "sh", .program = "sh", .args = {"-c", "exit 0"}});
      });
      (void)owl::async::processes();
      f.get();
    }
  }
};

QTEST_GUILESS_MAIN(TestOwlProcess)
#include "tst_owlprocess.moc"
