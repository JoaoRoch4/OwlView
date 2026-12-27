// SPDX-License-Identifier: BSD-3-Clause

#include <owl/async/registry.h>
#include <pthread.h>

#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>
#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "calltree.h"
#include "profiler.h"
#include "sampler.h"
#include "stacktext.h"
#include "symbols.h"

// The debuggable apps' own profiler (src/core/profiler).
using owl::core::profiler::CallTree;
using owl::core::profiler::functionsOf;
using owl::core::profiler::Owner;
using owl::core::profiler::Profiler;
using owl::core::profiler::Recording;
using owl::core::profiler::Sample;
using owl::core::profiler::Sampler;
using owl::core::profiler::shortName;
using owl::core::profiler::stackText;
using owl::core::profiler::Symbols;
using namespace std::chrono_literals;

namespace {

std::atomic<bool> running{false};
volatile double sink = 0;

// Not inlined, and each with something left to do after its call: a function
// that ends in a call may leave no frame.
[[gnu::noinline]] void profiledLeaf() {
  for (int i = 0; i < 2000; ++i) sink = sink + (i * 0.5);
}
[[gnu::noinline]] void profiledMiddle() {
  for (int i = 0; i < 10; ++i) profiledLeaf();
  sink = sink + 1;
}
[[gnu::noinline]] void profiledTop() {
  while (running) profiledMiddle();
  sink = sink + 1;
}
[[gnu::noinline]] void profiledSleeper() {
  while (running) std::this_thread::sleep_for(20ms);
  sink = sink + 1;
}

/** A named thread at body, until running is false. */
std::jthread threadAt(const char* name, void (*body)()) {
  running = true;
  return std::jthread([name, body] {
    pthread_setname_np(pthread_self(), name);
    body();
  });
}

/** An address inside a function, as a sample has it. */
std::uintptr_t inside(void (*function)()) {
  return std::bit_cast<std::uintptr_t>(function) + 4;
}

const CallTree::Node* named(const CallTree& tree, const std::string& label) {
  const auto found =
      std::ranges::find_if(tree.nodes(), [&label](const CallTree::Node& node) {
        return node.label.ends_with(label);
      });
  return found == tree.nodes().end() ? nullptr : &*found;
}

/** A sample of the leaf called by the middle, by the top. */
Sample deep() {
  return {.thread = 7,
          .frames = {inside(&profiledLeaf), inside(&profiledMiddle),
                     inside(&profiledTop)}};
}

}  // namespace

class TestProfiler : public QObject {
  Q_OBJECT

 private slots:
  void cleanup() { running = false; }

  void namesAreShort_data() {
    QTest::addColumn<QString>("whole");
    QTest::addColumn<QString>("shown");
    const auto row = [](const char* whole, const char* shown) {
      QTest::newRow(whole) << QString::fromLatin1(whole)
                           << QString::fromLatin1(shown);
    };
    row("main", "main");
    row("QObject::event(QEvent*)", "QObject::event");
    row("void owl::media::Thumbs::make<int>(QString const&, int) const",
        "owl::media::Thumbs::make");
    row("owl::core::(anonymous namespace)::Mill::run()",
        "owl::core::Mill::run");
    row("bool operator==<char>(std::string const&, char const*)", "operator==");
    row("std::ostream& std::operator<< <char>(std::ostream&, char)",
        "std::operator<<");
    row("owl::A::operator()(int) const", "owl::A::operator()");
    row("owl::A::operator bool() const", "owl::A::operator bool");
    row("owl::f(int)::{lambda(int)#1}::operator()(int) const",
        "owl::f::{lambda#1}::operator()");
    row("operator new(unsigned long)", "operator new");
    row("owl::Y::~Y()", "owl::Y::~Y");
    row("foo(int) [clone .cold]", "foo");
    row("", "");
  }
  void namesAreShort() {
    QFETCH(const QString, whole);
    QFETCH(const QString, shown);
    QCOMPARE(QString::fromStdString(shortName(whole.toStdString())), shown);
  }

  void anAddressHasItsFunction() {
    Symbols symbols;
    const auto& leaf = symbols.at(inside(&profiledLeaf));
    QVERIFY(leaf.known);
    QVERIFY(leaf.name.contains("profiledLeaf"));
    QCOMPARE(leaf.owner, Owner::kApp);
    QCOMPARE(leaf.file, std::string("tst_profiler"));
    QCOMPARE(leaf.start, std::bit_cast<std::uintptr_t>(&profiledLeaf));
    // Qt's, by its own library.
    const auto& qt = symbols.at(std::bit_cast<std::uintptr_t>(&qVersion) + 1);
    QCOMPARE(qt.owner, Owner::kQt);
    // Nobody's code.
    QVERIFY(!symbols.at(8).known);
  }

  // What the processor did is in the graph, under the thread that did it;
  // what slept isn't.
  void whereTheProcessorWent() {
    const std::jthread busy = threadAt("mill", &profiledTop);
    const std::jthread asleep = threadAt("sleeper", &profiledSleeper);
    Sampler sampler;
    QVERIFY(sampler.start(200));
    QVERIFY(!sampler.start(200));  // One at a time.
    std::this_thread::sleep_for(300ms);
    // One born meanwhile comes in too.
    const std::jthread late = threadAt("late", &profiledTop);
    std::this_thread::sleep_for(50ms);
    sampler.look();
    std::this_thread::sleep_for(300ms);
    const Recording recording = sampler.stop();
    running = false;
    QVERIFY(recording.length >= 600ms);
    QCOMPARE(recording.lost, std::size_t{0});

    Symbols symbols;
    const CallTree tree(recording, symbols);
    const CallTree::Node* mill = named(tree, "mill");
    const CallTree::Node* leaf = named(tree, "profiledLeaf");
    QVERIFY(mill && leaf);
    QVERIFY(named(tree, "late"));
    QVERIFY(!named(tree, "profiledSleeper"));
    // Its caller, and that one's.
    const auto& nodes = tree.nodes();
    const CallTree::Node& middle =
        nodes[static_cast<std::size_t>(leaf->parent)];
    QVERIFY(middle.label.ends_with("profiledMiddle"));
    QVERIFY(nodes[static_cast<std::size_t>(middle.parent)].label.ends_with(
        "profiledTop"));
    QVERIFY(leaf->total * 10 > middle.total * 8);
    QVERIFY(tree.folded().contains("mill;"));
    // Nothing is sampled any more, and another recording can start.
    QVERIFY(sampler.stop().samples.empty());
    QVERIFY(sampler.start(100));
  }

  // Every thread's call stack now, the sleeping ones too.
  void everyThreadsStack() {
    const std::jthread asleep = threadAt("sleeper", &profiledSleeper);
    std::this_thread::sleep_for(50ms);
    const QStringList lines = stackText();
    running = false;
    const auto thread = std::ranges::find_if(lines, [](const QString& line) {
      return line.startsWith(QStringLiteral("sleeper ("));
    });
    QVERIFY(thread != lines.end());
    QVERIFY(lines.join(QLatin1Char('\n'))
                .contains(QStringLiteral("profiledSleeper  tst_profiler")));
    // This thread's own, by name.
    QVERIFY(lines.join(QLatin1Char('\n'))
                .contains(QStringLiteral("TestProfiler::everyThreadsStack")));
  }

  // The app's names for its threads, and one that is no more.
  void oneThreadsStack() {
    const owl::async::Busy busy("looking at itself");
    const std::jthread asleep = threadAt("sleeper", &profiledSleeper);
    QVERIFY(stackText(1).first().startsWith(QStringLiteral("No answer")));
  }

  // The graph: each function under its caller, as wide as its samples.
  void theGraphsPlaces() {
    Recording recording;
    recording.threads = {{7, "mill"}, {8, "other"}};
    for (int i = 0; i < 3; ++i) recording.samples.push_back(deep());
    recording.samples.push_back(
        {.thread = 8, .frames = {inside(&profiledSleeper)}});
    Symbols symbols;
    const CallTree tree(recording, symbols);
    QCOMPARE(tree.samples(), std::size_t{4});
    const auto whole = tree.blocks(0, 0.01);
    QCOMPARE(whole.size(), std::size_t{7});
    const auto of = [&tree, &whole](const std::string& label) {
      return *std::ranges::find_if(whole, [&](const CallTree::Block& block) {
        return tree.nodes()[static_cast<std::size_t>(block.node)]
            .label.ends_with(label);
      });
    };
    QCOMPARE(of("mill").width, 0.75);
    QCOMPARE(of("mill").depth, 1);
    QCOMPARE(of("profiledLeaf").width, 0.75);
    QCOMPARE(of("profiledLeaf").depth, 4);
    QCOMPARE(of("other").left, 0.75);
    QCOMPARE(of("other").width, 0.25);
    // Too narrow for an eye: left out.
    QCOMPARE(tree.blocks(0, 0.3).size(), std::size_t{5});

    // One function's: its callers over it, all of them whole.
    const auto near = tree.blocks(of("profiledMiddle").node, 0.01);
    QCOMPARE(near.size(), std::size_t{5});
    QVERIFY(std::ranges::all_of(near, [](const CallTree::Block& block) {
      return block.left == 0 && block.width == 1;
    }));
    QCOMPARE(std::ranges::count(near, true, &CallTree::Block::above), 3);

    QVERIFY(tree.hottest(1).front().first->label.ends_with("profiledLeaf"));
    QCOMPARE(tree.hottest(1).front().second, std::size_t{3});
    QVERIFY(tree.folded().contains("profiledLeaf 3\n"));
  }

  // A sample that stands for several ticks counts for them.
  void aSamplesWeight() {
    Recording recording;
    recording.threads = {{7, "mill"}};
    recording.samples.push_back(deep());
    recording.samples.back().weight = 5;
    Symbols symbols;
    QCOMPARE(CallTree(recording, symbols).samples(), std::size_t{5});
  }

  // arm64: in a function that calls nothing, only the link register knows
  // who called it; once it made a call, the register leads into itself.
  void theLinkRegistersCaller() {
    Symbols symbols;
    Sample sample{.thread = 7,
                  .frames = {inside(&profiledLeaf), inside(&profiledTop)},
                  .link = inside(&profiledMiddle)};
    auto functions = functionsOf(sample, symbols);
    QCOMPARE(functions.size(), std::size_t{3});
    QVERIFY(functions[1]->name.contains("profiledMiddle"));
    sample.link = inside(&profiledLeaf);
    QCOMPARE(functionsOf(sample, symbols).size(), std::size_t{2});
    sample.link = sample.frames[1];
    QCOMPARE(functionsOf(sample, symbols).size(), std::size_t{2});
  }

  // What the window and the commands use.
  void recordedInTheBackground() {
    const std::jthread busy = threadAt("mill", &profiledTop);
    Profiler profiler;
    QCOMPARE(Profiler::instance(), &profiler);
    QVERIFY(Profiler::available());
    QSignalSpy recorded(&profiler, &Profiler::recorded);
    QVERIFY(profiler.record(1));
    QCOMPARE(profiler.state(), Profiler::Recording);
    QCOMPARE(profiler.left(), 1);
    QVERIFY(!profiler.record(1));
    QVERIFY(!profiler.look());
    QVERIFY(recorded.wait(20000));
    running = false;
    QCOMPARE(profiler.state(), Profiler::Idle);
    QCOMPARE(profiler.view(), Profiler::Graph);
    QVERIFY(profiler.hottest(5).contains(QStringLiteral("profiledLeaf")));
    QVERIFY(profiler.folded().contains(QStringLiteral("profiledMiddle;")));
    QVERIFY(profiler.rows() >= 5);
    // The whole; then a function's own graph.
    QCOMPARE(profiler.focusName(), QStringLiteral("Whole app"));
    const auto blocks = profiler.blocks();
    const auto middle = std::ranges::find_if(blocks, [](const auto& block) {
      return block.label.endsWith(QStringLiteral("profiledMiddle"));
    });
    QVERIFY(middle != blocks.end());
    profiler.setFocus(middle->node);
    QVERIFY(profiler.focusName().contains(QStringLiteral("profiledMiddle")));
    QVERIFY(profiler.focusTime().contains(QStringLiteral(" ms (")));
    QVERIFY(profiler.blocks().first().above);
    profiler.setFocus(-1);  // Nowhere: it stays.
    QCOMPARE(profiler.focus(), middle->node);
  }

  void aRecordingEndsWhenAsked() {
    Profiler profiler;
    QSignalSpy recorded(&profiler, &Profiler::recorded);
    QVERIFY(profiler.record(Profiler::kLongest));
    profiler.stop();
    QVERIFY(recorded.wait(20000));
  }

  // Gone in the middle of one: it ends first.
  void goneWhileItRecords() {
    auto profiler = std::make_unique<Profiler>();
    QVERIFY(profiler->record(Profiler::kLongest));
    profiler.reset();
    QCOMPARE(Profiler::instance(), nullptr);
  }
};

QTEST_GUILESS_MAIN(TestProfiler)
#include "tst_profiler.moc"
