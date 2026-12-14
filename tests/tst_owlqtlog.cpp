// SPDX-License-Identifier: BSD-3-Clause

// owl::external::qt::log (owl-stl's include/owl/external/qt/log): owl::log
// for Qt, with templates, the level changed at run time and no macros (the
// user, 2026-12-14: "o log tem que ser igual o original, com templates e
// nível dinâmico em tempo de execução, sem macros"); its categories, the
// Qt types in a format, the bridge for Qt's own messages and the ring the
// log window reads.

#include <owl/external/qt/log/bridge.h>
#include <owl/external/qt/log/category.h>
#include <owl/external/qt/log/fanout.h>
#include <owl/external/qt/log/format.h>
#include <owl/external/qt/log/logger.h>
#include <owl/external/qt/log/ring.h>

#include <QByteArray>
#include <QList>
#include <QString>
#include <QTest>
#include <QUrl>
#include <array>
#include <atomic>
#include <thread>
#include <utility>

namespace {

namespace qlog = owl::external::qt::log;
using owl::log::Level;

constinit qlog::Category kCat("owl.test");
constinit qlog::Category kOther("owl.other");

/** A sink that keeps every record it gets. */
struct Keeper {
  QList<qlog::Record> records;
  void keep(const qlog::Record& record) { records.append(record); }
  qlog::Sink sink() { return qlog::Sink::bind<&Keeper::keep>(*this); }
};

/** What reached the handler installed before the bridge. */
struct Earlier {
  QList<std::pair<QtMsgType, QString>> lines;
  bool abortOnFatal = false;
};
Earlier* earlier = nullptr;

void earlierHandler(QtMsgType type, const QMessageLogContext&,
                    const QString& text) {
  if (earlier != nullptr) earlier->lines.append({type, text});
}

/** A sink that logs from inside itself, as a file that fails to open. */
void warnInside(const qlog::Record&) { qWarning("inside the sink"); }

int beforeFatalCalls = 0;
void countBeforeFatal() { ++beforeFatalCalls; }

}  // namespace

class TestOwlQtLog : public QObject {
  Q_OBJECT

 private slots:
  void init() {
    kCat.set_level(std::nullopt);
    kOther.set_level(std::nullopt);
  }

  void infoReachesTheSink() {
    Keeper keeper;
    const qlog::Logger log(owl::log::Build::kRelease, keeper.sink());
    const int line = __LINE__ + 1;
    log.info(kCat, "{} de {}", QString("a"), QUrl("file:///b"));
    QCOMPARE(keeper.records.size(), 1);
    const qlog::Record& record = keeper.records.first();
    QCOMPARE(record.message, QString("a de file:///b"));
    QCOMPARE(record.level, Level::kInfo);
    QCOMPARE(record.category, QString("owl.test"));
    QCOMPARE(static_cast<int>(record.where.line()), line);
    QVERIFY(record.time.isValid());
  }

  // A format that doesn't match its arguments is a compile error, as
  // std::format's: a consteval check, which a requires-expression can't
  // catch, so no test here (owl::log's own works the same way).
  void qtTypesFormat() {
    Keeper keeper;
    const qlog::Logger log(owl::log::Build::kRelease, keeper.sink());
    log.warning(kCat, "{}|{}|{}|{}", QStringView(u"v"), QByteArray("b"),
                QLatin1StringView("l"), QString::fromUtf8("ação"));
    QCOMPARE(keeper.records.first().message, QString::fromUtf8("v|b|l|ação"));
  }

  void levelAndCategoryChangeAtRunTime() {
    Keeper keeper;
    qlog::Logger log(owl::log::Build::kRelease, keeper.sink());
    log.debug(kCat, "hidden");
    QCOMPARE(keeper.records.size(), 0);  // Release starts at info.

    kCat.set_level(Level::kDebug);  // The category, not the logger.
    log.debug(kCat, "shown");
    log.debug(kOther, "hidden");
    QCOMPARE(keeper.records.size(), 1);
    QCOMPARE(keeper.records.first().message, QString("shown"));

    log.set_level(Level::kError);
    kCat.set_level(std::nullopt);
    log.warning(kCat, "hidden");
    QCOMPARE(keeper.records.size(), 1);

    log.set_level(Level::kInfo);
    log.set_enabled(false);
    log.error(kCat, "hidden");
    QCOMPARE(keeper.records.size(), 1);

    // From another thread, the change is seen at once.
    log.set_enabled(true);
    std::jthread([&log] { log.set_level(Level::kWarning); }).join();
    log.info(kCat, "hidden");
    log.warning(kCat, "shown");
    QCOMPARE(keeper.records.size(), 2);
  }

  void longMessageIsCut() {
    Keeper keeper;
    const qlog::Logger log(owl::log::Build::kRelease, keeper.sink());
    log.info(kCat, "{}", QString(3000, QChar('x')));
    const QString& message = keeper.records.first().message;
    QVERIFY(message.endsWith("..."));
    QVERIFY(message.toUtf8().size() <=
            static_cast<qsizetype>(owl::log::kMessageSize));
  }

  void forwardKeepsTheMessage() {
    Keeper keeper;
    const qlog::Logger log(owl::log::Build::kRelease, keeper.sink());
    log.forward(kCat, Level::kWarning, QString("ready {}"),
                std::source_location::current());
    QCOMPARE(keeper.records.first().message, QString("ready {}"));
    log.forward(kCat, Level::kDebug, QString("below"),
                std::source_location::current());
    QCOMPARE(keeper.records.size(), 1);
  }

  void fanoutCallsEverySinkInOrder() {
    Keeper first;
    Keeper second;
    qlog::Fanout<2> fanout({first.sink(), second.sink()});
    const qlog::Logger log(owl::log::Build::kRelease, fanout.sink());
    log.info(kCat, "both");
    QCOMPARE(first.records.size(), 1);
    QCOMPARE(second.records.size(), 1);
  }

  void bridgeForwardsQtMessages() {
    Earlier seen;
    earlier = &seen;
    qInstallMessageHandler(earlierHandler);
    {
      Keeper keeper;
      const qlog::Logger log(owl::log::Build::kRelease, keeper.sink());
      const qlog::QtBridge bridge(log);
      qWarning("from qt");
      qDebug("below the level");
      QCOMPARE(keeper.records.size(), 1);
      QCOMPARE(keeper.records.first().level, Level::kWarning);
      QCOMPARE(keeper.records.first().message, QString("from qt"));
      // The handler before it still gets every line, at any level.
      QCOMPARE(seen.lines.size(), 2);
    }
    qInstallMessageHandler(nullptr);
    earlier = nullptr;
  }

  void destructorRestoresTheHandler() {
    Earlier seen;
    earlier = &seen;
    qInstallMessageHandler(earlierHandler);
    {
      Keeper keeper;
      const qlog::Logger log(owl::log::Build::kRelease, keeper.sink());
      const qlog::QtBridge bridge(log);
    }
    qWarning("after the bridge");
    QCOMPARE(seen.lines.size(), 1);
    qInstallMessageHandler(nullptr);
    earlier = nullptr;
  }

  void sinkThatWarnsDoesNotDeadlock() {
    Earlier seen;
    earlier = &seen;
    qInstallMessageHandler(earlierHandler);
    {
      const qlog::Logger log(owl::log::Build::kRelease,
                             qlog::Sink::of<&warnInside>());
      const qlog::QtBridge bridge(log);
      log.info(kCat, "outer");  // Its sink warns: no deadlock.
      QCOMPARE(seen.lines.size(), 1);
      QCOMPARE(seen.lines.first().second, QString("inside the sink"));
    }
    qInstallMessageHandler(nullptr);
    earlier = nullptr;
  }

  void fatalCallsBeforeFatal() {
    Earlier seen;
    earlier = &seen;
    qInstallMessageHandler(earlierHandler);  // Doesn't abort.
    beforeFatalCalls = 0;
    {
      Keeper keeper;
      const qlog::Logger log(owl::log::Build::kRelease, keeper.sink());
      const qlog::QtBridge bridge(
          log, owl::HDelegate<void()>::of<&countBeforeFatal>());
      // The handler qFatal() would call, called here directly: qFatal()
      // itself aborts after its handler returns.
      const QtMessageHandler current = qInstallMessageHandler(nullptr);
      qInstallMessageHandler(current);
      const QMessageLogContext context;
      current(QtFatalMsg, context, QString("dying"));
      QCOMPARE(beforeFatalCalls, 1);
      QCOMPARE(keeper.records.first().level, Level::kError);
    }
    qInstallMessageHandler(nullptr);
    earlier = nullptr;
  }

  void ringKeepsTheLastN() {
    qlog::Ring ring(3);
    std::atomic<int> told = 0;
    struct Counter {
      std::atomic<int>* count;
      void tell() { ++*count; }
    } counter{&told};
    ring.set_notify(owl::HDelegate<void()>::bind<&Counter::tell>(counter));
    const qlog::Logger log(owl::log::Build::kRelease, ring.sink());
    for (int i = 1; i <= 5; ++i) log.info(kCat, "line {}", i);
    QCOMPARE(ring.last(), 5);
    const QList<qlog::Ring::Line> lines = ring.since(0);
    QCOMPARE(lines.size(), 3);
    QCOMPARE(lines.at(0).seq, 3);
    QCOMPARE(lines.at(2).seq, 5);
    QCOMPARE(lines.at(2).record.message, QString("line 5"));
    QCOMPARE(ring.since(4).size(), 1);
    QCOMPARE(told.load(), 5);
  }
};

QTEST_GUILESS_MAIN(TestOwlQtLog)
#include "tst_owlqtlog.moc"
