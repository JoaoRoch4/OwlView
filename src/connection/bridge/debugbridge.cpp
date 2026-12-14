// SPDX-License-Identifier: BSD-3-Clause

#include "debugbridge.h"

#ifdef MEDIAPLAYER_DEBUG_BRIDGE
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMetaProperty>
#include <QQuickItem>
#include <QRectF>
#include <QTest>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

#include "addresses.h"
#include "applog.h"
#include "preferences.h"
#include "thumbservice.h"
#endif

namespace owl::connection::bridge {

DebugBridge::DebugBridge(QObject* parent) : QObject(parent) {}

DebugBridge::~DebugBridge() = default;

void DebugBridge::setWindow(QQuickWindow* window) {
  if (window == window_) return;
  window_ = window;
  emit windowChanged();
}

void DebugBridge::setPlayerSession(QObject* session) {
  if (session == session_) return;
  session_ = session;
  emit playerSessionChanged();
}

void DebugBridge::setMediaLists(QObject* lists) {
  if (lists == lists_) return;
  lists_ = lists;
  emit mediaListsChanged();
}

void DebugBridge::setHomeShown(bool shown) {
  if (shown == home_shown_) return;
  home_shown_ = shown;
  emit screenChanged();
}

void DebugBridge::setHomeTab(const QString& tab) {
  if (tab == home_tab_) return;
  home_tab_ = tab;
  emit screenChanged();
}

void DebugBridge::setDrawer(const QString& drawer) {
  if (drawer == drawer_) return;
  drawer_ = drawer;
  emit screenChanged();
}

#ifdef MEDIAPLAYER_DEBUG_BRIDGE

namespace {

QString text(const QJsonObject& object) {
  return QString::fromUtf8(
      QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QString error(const QString& why) {
  return text(QJsonObject{{QStringLiteral("error"), why}});
}

const QString kHidden = text(QJsonObject{{QStringLiteral("hidden"), true}});

/**
 * The QML type's name ("SceneThumbnail" of "SceneThumbnail_QMLTYPE_12"), or
 * the C++ class's own, without its namespace ("Draw" of
 * "owl::presentation::style::Draw"), as before the app's classes were in
 * owl::.
 */
QString typeOf(const QObject* object) {
  QString name = QString::fromLatin1(object->metaObject()->className());
  const qsizetype scope = name.lastIndexOf(QStringLiteral("::"));
  if (scope >= 0) name.remove(0, scope + 2);
  const qsizetype qml = name.indexOf(QStringLiteral("_QML"));
  if (qml > 0) name.truncate(qml);
  return name;
}

/** Accessible.name: the attached object is a child of its item. */
QString accessibleName(const QQuickItem* item) {
  for (const QObject* child : item->children()) {
    if (qstrcmp(child->metaObject()->className(), "QQuickAccessibleAttached") ==
        0) {
      return child->property("name").toString();
    }
  }
  return {};
}

bool shows(const QQuickItem* item) {
  return item->isVisible() && item->opacity() > 0;
}

/**
 * Every item that shows and lies at least partly in the window, depth
 * first, as visit(item, scene rect, depth); visit returns false to stop.
 */
void walk(QQuickItem* item, const QRectF& window, int depth,
          const std::function<bool(QQuickItem*, const QRectF&, int)>& visit,
          bool& stopped) {
  if (stopped || !shows(item)) return;
  const QRectF rect = item->mapRectToScene(item->boundingRect());
  if (rect.intersects(window) && !visit(item, rect, depth)) {
    stopped = true;
    return;
  }
  for (QQuickItem* child : item->childItems()) {
    walk(child, window, depth + 1, visit, stopped);
  }
}

/**
 * A figure in kB from /proc/self/status; 0 off Linux. Its line is
 * `<name>:`.
 */
int procKb(const QByteArray& name) {
  QFile status(QStringLiteral(OWL_PROC_STATUS));
  if (!status.open(QIODevice::ReadOnly)) return 0;
  for (const QByteArray& line : status.readAll().split('\n')) {
    if (line.startsWith(name + ':')) {
      return line.mid(name.size() + 1).trimmed().split(' ').value(0).toInt();
    }
  }
  return 0;
}

QQuickItem* itemNamed(QQuickWindow* window, const QString& name) {
  QQuickItem* found = nullptr;
  bool stopped = false;
  const QRectF all(QPointF(0, 0), window->size());
  walk(
      window->contentItem(), all, 0,
      [&found, &name](QQuickItem* item, const QRectF& /*rect*/, int) {
        if (item->objectName() != name) return true;
        found = item;
        return false;
      },
      stopped);
  return found;
}

}  // namespace

bool DebugBridge::available() { return true; }

bool DebugBridge::onScreen() const {
  return window_ && window_->isExposed() && window_->contentItem();
}

QString DebugBridge::state() const {
  QJsonObject thumbs;
  if (const owl::media::thumbs::ThumbService* service =
          owl::media::thumbs::ThumbService::instance()) {
    const owl::media::thumbs::ThumbService::QueueState queue =
        service->queueState();
    thumbs = QJsonObject{{QStringLiteral("waiting"), queue.waiting},
                         {QStringLiteral("onScreen"), queue.onScreen},
                         {QStringLiteral("probes"), queue.probes},
                         {QStringLiteral("decoderLent"), queue.decoderLent},
                         {QStringLiteral("answersOpen"), queue.answersOpen},
                         {QStringLiteral("making"), queue.making},
                         {QStringLiteral("makingForMs"),
                          static_cast<double>(queue.makingForMs)}};
  }
  QJsonObject screen{{QStringLiteral("home"), home_shown_},
                     {QStringLiteral("homeTab"), home_tab_},
                     {QStringLiteral("drawer"), drawer_},
                     {QStringLiteral("onScreen"), onScreen()}};
  if (session_) {
    if (const QObject* player =
            session_->property("player").value<QObject*>()) {
      screen.insert(QStringLiteral("playing"),
                    player->property("source").toUrl().toString());
      screen.insert(QStringLiteral("positionMs"),
                    player->property("position").toDouble());
      screen.insert(QStringLiteral("durationMs"),
                    player->property("duration").toDouble());
    }
  }
  return text(
      QJsonObject{{QStringLiteral("thumbs"), thumbs},
                  {QStringLiteral("memory"),
                   QJsonObject{{QStringLiteral("rssKb"), procKb("VmRSS")},
                               {QStringLiteral("swapKb"), procKb("VmSwap")}}},
                  {QStringLiteral("screen"), screen}});
}

QString DebugBridge::log(double since) const {
  QJsonArray lines;
  // The app's log in memory (src/core/applog), as before: the time and the
  // message.
  owl::core::applog::AppLog& app_log = owl::core::applog::AppLog::instance();
  for (const auto& line : app_log.ring().since(static_cast<qint64>(since))) {
    lines.append(
        QJsonObject{{QStringLiteral("seq"), static_cast<double>(line.seq)},
                    {QStringLiteral("time"),
                     line.record.time.toString(QStringLiteral("HH:mm:ss.zzz"))},
                    {QStringLiteral("text"), line.record.message}});
  }
  return text(QJsonObject{
      {QStringLiteral("lines"), lines},
      {QStringLiteral("last"), static_cast<double>(app_log.ring().last())}});
}

QString DebugBridge::tree() const {
  if (!onScreen()) return kHidden;
  QJsonArray items;
  bool truncated = false;
  bool stopped = false;
  const QRectF all(QPointF(0, 0), window_->size());
  walk(
      window_->contentItem(), all, 0,
      [&items, &truncated](QQuickItem* item, const QRectF& rect, int depth) {
        if (items.size() >= kMaxItems) {
          truncated = true;
          return false;
        }
        QJsonObject entry{{QStringLiteral("type"), typeOf(item)},
                          {QStringLiteral("x"), rect.x()},
                          {QStringLiteral("y"), rect.y()},
                          {QStringLiteral("w"), rect.width()},
                          {QStringLiteral("h"), rect.height()},
                          {QStringLiteral("depth"), depth}};
        if (!item->objectName().isEmpty()) {
          entry.insert(QStringLiteral("objectName"), item->objectName());
        }
        const QString name = accessibleName(item);
        if (!name.isEmpty()) entry.insert(QStringLiteral("name"), name);
        const QVariant label = item->property("text");
        if (label.typeId() == QMetaType::QString &&
            !label.toString().isEmpty()) {
          entry.insert(QStringLiteral("text"), label.toString());
        }
        items.append(entry);
        return true;
      },
      stopped);
  return text(QJsonObject{{QStringLiteral("items"), items},
                          {QStringLiteral("truncated"), truncated}});
}

QString DebugBridge::find(const QString& objectName) const {
  if (!onScreen()) return kHidden;
  const QQuickItem* item = itemNamed(window_, objectName);
  if (!item) return text(QJsonObject{{QStringLiteral("missing"), true}});
  const QPointF center = item->mapRectToScene(item->boundingRect()).center();
  return text(QJsonObject{{QStringLiteral("x"), center.x()},
                          {QStringLiteral("y"), center.y()}});
}

/**
 * Through Qt's window system queue, as a finger's would come (QTest's
 * injection, which the screen tests use too): an event sent straight to the
 * window skips QGuiApplication, so the item that took the press never gets
 * the moves, and a list never scrolls.
 *
 * QTest stamps each event 1 ms after the one before, whatever the time: a
 * drag over a second reached a list as a flick of a few ms, and it flung.
 * Each event carries the real time instead (never before the last one), and
 * a delay of 0 keeps the release from jumping the stamps past the
 * double-click interval, which would put the next gesture's 1 ms apart again.
 */
void DebugBridge::send(int type, QPointF point, bool /*down*/) {
  if (!window_) return;
  static QElapsedTimer clock;
  static int base = 0;
  if (!clock.isValid()) {
    clock.start();
    base = QTest::lastMouseTimestamp;
  }
  // QTest adds 1 to it for the event.
  QTest::lastMouseTimestamp = std::max(
      QTest::lastMouseTimestamp, base + static_cast<int>(clock.elapsed()) - 1);
  const QPoint at = point.toPoint();
  if (type == QEvent::MouseButtonPress) {
    QTest::mousePress(window_, Qt::LeftButton, Qt::NoModifier, at, 0);
  } else if (type == QEvent::MouseMove) {
    QTest::mouseMove(window_, at, 0);
  } else {
    QTest::mouseRelease(window_, Qt::LeftButton, Qt::NoModifier, at, 0);
  }
}

QString DebugBridge::gesture(const QString& kind, double x1, double y1,
                             double x2, double y2, int ms) {
  if (!onScreen()) return kHidden;
  if (busy_) return text(QJsonObject{{QStringLiteral("busy"), true}});
  const bool tap = kind == QLatin1String("tap");
  const bool drag = kind == QLatin1String("drag");
  if (!tap && !drag && kind != QLatin1String("hold")) {
    return error(QStringLiteral("no gesture ") + kind);
  }
  const int length = tap ? kTapMs : std::max(ms, kStepMs);
  // On the window: a finger can't leave the screen, and far coordinates
  // would make millions of steps (and overflow an int).
  const auto onWindow = [this](double x, double y) {
    return QPointF(std::clamp(x, 0.0, std::max(0.0, window_->width() - 1.0)),
                   std::clamp(y, 0.0, std::max(0.0, window_->height() - 1.0)));
  };
  const QPointF from = onWindow(x1, y1);
  const QPointF to = drag ? onWindow(x2, y2) : from;
  busy_ = true;
  const int generation = ++generation_;
  send(QEvent::MouseButtonPress, from, true);
  if (drag) {
    // Steps of at most kStepMs and 16 px, so the drag passes the threshold
    // a list starts moving at.
    const double distance = std::hypot(to.x() - from.x(), to.y() - from.y());
    const int steps = std::max(
        {1, static_cast<int>(std::ceil(distance / 16)), length / kStepMs});
    for (int step = 1; step <= steps; ++step) {
      const double part = static_cast<double>(step) / steps;
      const QPointF at = from + (to - from) * part;
      QTimer::singleShot(length * step / steps, this, [this, generation, at] {
        if (generation == generation_) {
          send(QEvent::MouseMove, at, true);
        }
      });
    }
  }
  QTimer::singleShot(length, this, [this, generation, to] {
    if (generation != generation_) return;
    send(QEvent::MouseButtonRelease, to, false);
    busy_ = false;
  });
  return text(QJsonObject{{QStringLiteral("endsInMs"), length}});
}

QString DebugBridge::command(const QString& name, const QString& args) {
  // What command() hands each command: the bridge, the command's JSON
  // arguments and the answer when it was done.
  struct Call {
    DebugBridge& self;
    const QJsonObject& given;
    const QString& done;

    QString string(const char* key) const {
      return given.value(QLatin1String(key)).toString();
    }
  };
  // A command and what it does, answering done or an error: a table, not a
  // ladder of ifs (the user, 2026-12-07: "procure por pilhas de if e
  // substitua por variant com ponteiro de função ou lambda e array
  // constexpr. nao por std function que ocupa heap"). The lambdas capture
  // nothing, so each is a plain function pointer, and as a local class of
  // command() they reach the bridge's private members.
  struct NamedCommand {
    QLatin1StringView name;
    QString (*run)(const Call& call);
  };
  static constexpr auto kCommands = std::to_array<NamedCommand>({
      {QLatin1StringView("home"),
       [](const Call& c) {
         emit c.self.homeRequested(c.string("tab"));
         return c.done;
       }},
      {QLatin1StringView("drawer"),
       [](const Call& c) {
         emit c.self.drawerRequested(c.string("which"));
         return c.done;
       }},
      {QLatin1StringView("showTab"),
       [](const Call& c) {
         if (!c.self.lists_ ||
             !QMetaObject::invokeMethod(c.self.lists_, "showTab",
                                        Q_ARG(QString, c.string("tab")))) {
           return error(QStringLiteral("no lists to show a tab of"));
         }
         return c.done;
       }},
      {QLatin1StringView("scrollTo"),
       [](const Call& c) {
         if (!c.self.onScreen()) {
           return error(QStringLiteral("the window isn't on screen"));
         }
         QQuickItem* list = itemNamed(c.self.window_, c.string("objectName"));
         if (!list) {
           return error(QStringLiteral("no list named ") +
                        c.string("objectName"));
         }
         // ListView.Contain (4): the item comes fully into view.
         constexpr int kContain = 4;
         if (!QMetaObject::invokeMethod(
                 list, "positionViewAtIndex",
                 Q_ARG(int, c.given.value(QStringLiteral("index")).toInt()),
                 Q_ARG(int, kContain))) {
           return error(c.string("objectName") + QStringLiteral(" is no list"));
         }
         return c.done;
       }},
      {QLatin1StringView("play"),
       [](const Call& c) {
         const QUrl url(c.string("url"));
         if (!url.isValid() || url.isEmpty()) {
           return error(QStringLiteral("no url"));
         }
         if (!c.self.session_ ||
             !QMetaObject::invokeMethod(c.self.session_, "playOutside",
                                        Q_ARG(QUrl, url),
                                        Q_ARG(QString, QString()))) {
           return error(QStringLiteral("no session to play in"));
         }
         return c.done;
       }},
      {QLatin1StringView("redoThumbs"),
       [](const Call& c) {
         owl::media::thumbs::ThumbService* thumbs =
             owl::media::thumbs::ThumbService::instance();
         if (!thumbs) return error(QStringLiteral("no thumbnail service"));
         thumbs->redoAll();
         return c.done;
       }},
      {QLatin1StringView("setPreference"),
       [](const Call& c) {
         owl::core::Preferences* prefs = owl::core::Preferences::instance();
         if (!prefs) return error(QStringLiteral("no preferences"));
         const QString property = c.string("name");
         const int index = prefs->metaObject()->indexOfProperty(
             property.toLatin1().constData());
         if (index < 0) {
           return error(QStringLiteral("no preference ") + property);
         }
         const QMetaProperty meta = prefs->metaObject()->property(index);
         QVariant value = c.given.value(QStringLiteral("value")).toVariant();
         if (!meta.isWritable() || !value.convert(meta.metaType()) ||
             !meta.write(prefs, value)) {
           return error(QStringLiteral("can't set ") + property);
         }
         return c.done;
       }},
  });
  const QJsonObject given = QJsonDocument::fromJson(args.toUtf8()).object();
  const QString done = text(QJsonObject{{QStringLiteral("done"), true}});
  const auto found = std::ranges::find_if(
      kCommands,
      [&name](const NamedCommand& command) { return name == command.name; });
  if (found == kCommands.end()) {
    return error(QStringLiteral("no command ") + name);
  }
  return found->run({.self = *this, .given = given, .done = done});
}

#else  // The release app: the type, with no behaviour.

bool DebugBridge::available() { return false; }
bool DebugBridge::onScreen() const { return false; }
QString DebugBridge::state() const { return QStringLiteral("{}"); }
QString DebugBridge::log(double /*since*/) const {
  return QStringLiteral("{}");
}
QString DebugBridge::tree() const { return QStringLiteral("{}"); }
QString DebugBridge::find(const QString& /*objectName*/) const {
  return QStringLiteral("{}");
}
void DebugBridge::send(int /*type*/, QPointF /*point*/, bool /*down*/) {}
QString DebugBridge::gesture(const QString& /*kind*/, double /*x1*/,
                             double /*y1*/, double /*x2*/, double /*y2*/,
                             int /*ms*/) {
  return QStringLiteral("{}");
}
QString DebugBridge::command(const QString& /*name*/, const QString& /*args*/) {
  return QStringLiteral("{}");
}

#endif

}  // namespace owl::connection::bridge

#include "moc_debugbridge.cpp"  // IWYU pragma: keep
