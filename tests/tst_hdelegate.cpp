// SPDX-License-Identifier: BSD-3-Clause

// stl::HDelegate and stl::HTalk (owl-stl's stl/hdelegate.h, htalk.h): every
// kind of call, without the heap, and the signal's order, disconnects and
// capacity. Beside Qt's headers on purpose: Qt's emit, slots and signals
// macros must not touch them.

#include <stl/hdelegate.h>
#include <stl/htalk.h>

#include <QTest>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

constexpr int twice(int x) { return x * 2; }
constexpr int thrice(int x) { return x * 3; }
constexpr void addOne(int& total) { total += 1; }
constexpr void addTen(int& total) { total += 10; }

struct Counter {
  int total = 0;
  void add(int x) { total += x; }
  int get() const { return total; }
};

// What the signals' slots write down, in the order they ran.
struct Recorder {
  std::vector<int> calls;
  void first(int x) { calls.push_back(x); }
  void second(int x) { calls.push_back(x * 100); }
};

using IntCall = stl::HDelegate<int(int)>;
using VoidCall = stl::HDelegate<void(int)>;

// Three words, copied as bytes: nothing behind them on the heap.
static_assert(sizeof(IntCall) <= 3 * sizeof(void*));
static_assert(std::is_trivially_copyable_v<IntCall>);
static_assert(std::is_trivially_copyable_v<stl::HDelegate<void(std::string)>>);

// What a constant expression can call: a function, named or at run time.
static_assert(IntCall::of<&twice>()(4) == 8);
static_assert(IntCall (&thrice)(4) == 12);
static_assert(IntCall([](int x) { return x + 1; })(4) == 5);
static_assert(!IntCall());
static_assert(IntCall() == IntCall(nullptr));
static_assert(IntCall::of<&twice>() == IntCall::of<&twice>());
static_assert(IntCall::of<&twice>() != IntCall::of<&thrice>());
// A named function and the same one at run time are different kinds.
static_assert(IntCall::of<&twice>() != IntCall(&twice));

// A signal works in a constant expression too, with named functions.
constexpr int said() {
  stl::HTalk<void(int&)> talk;
  if (!talk.connect<&addOne>() || !talk.connect<&addTen>()) return -1;
  int total = 0;
  talk.say(total);
  talk(total);
  return total;
}
static_assert(said() == 22);

// A temporary can't be bound: it would be gone before the call.
template <typename T>
concept BindsTemporary =
    requires { VoidCall::bind<&Counter::add>(std::declval<T>()); };
static_assert(!BindsTemporary<Counter>);
static_assert(!BindsTemporary<const Counter>);
// A const object takes only const members.
template <typename T>
concept BindsAdd =
    requires(T& object) { VoidCall::bind<&Counter::add>(object); };
static_assert(BindsAdd<Counter>);
static_assert(!BindsAdd<const Counter>);

}  // namespace

class TestHDelegate : public QObject {
  Q_OBJECT

 private slots:
  // A member function on its object, compared by member and object.
  void bindsAMember() {
    Counter counter;
    const auto add = VoidCall::bind<&Counter::add>(counter);
    add(2);
    add(3);
    QCOMPARE(counter.total, 5);
    const Counter& view = counter;
    QCOMPARE(stl::HDelegate<int()>::bind<&Counter::get>(view)(), 5);
    Counter other;
    QVERIFY(add == VoidCall::bind<&Counter::add>(counter));
    QVERIFY(add != VoidCall::bind<&Counter::add>(other));
  }

  // A callable kept by reference; a captureless lambda is a C pointer.
  void refsACallable() {
    int seen = 0;
    auto keep = [&seen](int x) { seen = x; };
    VoidCall::ref(keep)(7);
    QCOMPARE(seen, 7);
    const IntCall negate = [](int x) { return -x; };
    QCOMPARE(negate(4), -4);
    // The return converts, and a void delegate drops it.
    QCOMPARE(stl::HDelegate<long(int)>::of<&twice>()(3), 6L);
    VoidCall::of<&twice>()(3);
  }

  // An argument by value moves through once.
  void movesAnArgument() {
    std::string kept;
    auto take = [&kept](std::string text) { kept = std::move(text); };
    stl::HDelegate<void(std::string)>::ref(take)(std::string(64, 'x'));
    QCOMPARE(kept, std::string(64, 'x'));
  }

  // Slots in order, disconnected by what they call.
  void talksInOrder() {
    Recorder recorder;
    stl::HTalk<void(int)> talk;
    QVERIFY(talk.connect<&Recorder::first>(recorder));
    QVERIFY(talk.connect<&Recorder::second>(recorder));
    QCOMPARE(talk.size(), std::size_t{2});
    talk.say(1);
    QCOMPARE(recorder.calls, (std::vector<int>{1, 100}));
    QVERIFY(talk.disconnect<&Recorder::first>(recorder));
    QVERIFY(!talk.disconnect<&Recorder::first>(recorder));
    talk(2);
    QCOMPARE(recorder.calls, (std::vector<int>{1, 100, 200}));
    talk.clear();
    QVERIFY(talk.empty());
    talk.say(3);
    QCOMPARE(recorder.calls.size(), std::size_t{3});
  }

  // Full, it refuses; an empty slot is refused.
  void refusesWhenFull() {
    stl::HTalk<void(int&), 2> talk;
    QCOMPARE(talk.capacity(), std::size_t{2});
    QVERIFY(talk.connect<&addOne>());
    QVERIFY(talk.connect<&addTen>());
    QVERIFY(!talk.connect<&addOne>());
    QVERIFY(!stl::HTalk<void(int&)>().connect(stl::HDelegate<void(int&)>()));
    int total = 0;
    talk.say(total);
    QCOMPARE(total, 11);
  }

  // A slot that disconnects the next one during say(): that one isn't
  // called (its object could be gone), and one connected meanwhile waits
  // for the next say().
  void disconnectsDuringSay() {
    stl::HTalk<void(int)> talk;
    Recorder recorder;
    auto drop = [&](int) {
      static_cast<void>(talk.disconnect<&Recorder::second>(recorder));
      static_cast<void>(talk.connect<&Recorder::first>(recorder));
    };
    QVERIFY(talk.connect(VoidCall::ref(drop)));
    QVERIFY(talk.connect<&Recorder::second>(recorder));
    talk.say(5);
    QVERIFY(recorder.calls.empty());
    talk.say(6);
    QCOMPARE(recorder.calls, (std::vector<int>{6}));
  }
};

QTEST_MAIN(TestHDelegate)
#include "tst_hdelegate.moc"
