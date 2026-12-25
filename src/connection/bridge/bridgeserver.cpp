// SPDX-License-Identifier: BSD-3-Clause

#include "bridgeserver.h"

#include <owl/external/qt/async/async.h>

#include <QDateTime>
#include <QGuiApplication>
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <utility>

#include "addresses.h"
#include "appexit.h"
#include "applogcalls.h"
#include "notifications.h"
#include "preferences.h"
#include "serveraddresses.h"

#ifdef Q_OS_ANDROID
#include <QJniObject>
#else
#include <QDesktopServices>
#include <QUrl>
#endif

namespace owl::connection::bridge {

namespace {

/** The notification changes at most this often. */
constexpr qint64 kNotifyMs = 1000;
#ifdef Q_OS_ANDROID

/** android/src/com/rocha/owlview/BridgeService.kt. */
constexpr char kService[] = OWL_JNI_CLASS("BridgeService");
/**
 * Its update(): the context, the title, the text, the last contact, and the
 * actions: copy and its address, close, off.
 */
constexpr char kUpdate[] =
    "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;J"
    "Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;"
    "Ljava/lang/String;)V";
/** Its start(): update()'s arguments; false when Android refused. */
constexpr char kStart[] =
    "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;J"
    "Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;"
    "Ljava/lang/String;)Z";

QJniObject androidContext() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

#endif

/** Where the debug bridge is, and its token; off while that is empty. */
struct DebugOverride {
  QString host;
  QString token;
};

DebugOverride& debugOverrideState() {
  static DebugOverride state;
  return state;
}

/**
 * What dumpsys prints for agents (BridgeService.kt's dump()): the debug
 * bridge's address and token, or nothing. Never in the app's log.
 */
void publishAgent(const QString& line) {
#ifdef Q_OS_ANDROID
  QJniObject::callStaticMethod<void>(
      kService, "setAgent", "(Ljava/lang/String;)V",
      QJniObject::fromString(line).object<jstring>());
#else
  static_cast<void>(line);
#endif
}

}  // namespace

void BridgeServer::setDebugOverride(const QString& token, const QString& host) {
  DebugOverride& state = debugOverrideState();
  state.host = host;
  state.token = token.size() >= kMinDebugToken ? token : QString();
}

bool BridgeServer::debugOverride() {
  return !debugOverrideState().token.isEmpty();
}

BridgeServer::BridgeServer(BridgeApp* app, QObject* parent,
                           std::optional<quint16> port)
    : QObject(parent), app_(app), test_port_(port) {
  setStatus(tr("Waiting for the script"));
  notify_timer_.setSingleShot(true);
  connect(&notify_timer_, &QTimer::timeout, this,
          &BridgeServer::pushNotification);
  if (const owl::core::Preferences* prefs =
          owl::core::Preferences::instance()) {
    connect(prefs, &owl::core::Preferences::scriptBridgeChanged, this,
            &BridgeServer::update);
    // The script still has the old address: it listens at the new one, which
    // the notification shows until a request comes there.
    connect(prefs, &owl::core::Preferences::bridgeAddressChanged, this, [this] {
      authorized_ = false;
      if (script_.host) close(Surface::kScript);
      update();
      schedulePush();
    });
  }
  // The tile in the quick settings: what it shows, and its taps.
  connect(this, &BridgeServer::stateChanged, this,
          [this] { tile_.show(listening()); });
  connect(&tile_, &owl::android::app::BridgeTile::asked, this,
          &BridgeServer::switchFromTile);
  // The notification's Close (BridgeService.kt, AppExit.kt).
  owl::android::app::registerAppExit();
  if (qGuiApp) {
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
              if (state == Qt::ApplicationActive) update();
            });
  }
  // Once the app's objects are all made.
  QTimer::singleShot(0, this, &BridgeServer::update);
}

BridgeServer::~BridgeServer() {
  tile_.show(false);
  // The threads, before what their last words would reach.
  script_.host.reset();
  debug_.host.reset();
}

int BridgeServer::port() const {
  return script_.port > 0 ? script_.port : scriptAddress().port;
}

owl::core::LocalAddress BridgeServer::scriptAddress() const {
  if (test_port_) return {QStringLiteral(OWL_BRIDGE_HOST), *test_port_};
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  return prefs ? owl::core::LocalAddress::parse(prefs->bridgeAddress())
               : owl::core::LocalAddress{};
}

QString BridgeServer::debugHost() const { return debugOverrideState().host; }

void BridgeServer::switchFromTile(bool on) {
  owl::core::Preferences* const prefs = owl::core::Preferences::instance();
  if (!prefs) return;
  from_tile_ = on;
  prefs->setScriptBridge(on);
  // Switched on already in the settings, without a server (the port was
  // taken): another try.
  update();
}

void BridgeServer::switchDebug(bool on) {
  // Each time on, another address and token: who had the old ones asks again.
  setDebugOverride(on ? owl::core::drawSecret() : QString(),
                   owl::core::LocalAddress::draw().host);
  if (owl::core::Preferences* const prefs =
          owl::core::Preferences::instance()) {
    prefs->setDebugBridge(on);
  }
  setDebugError(QString());
  update();
  emit debugChanged();
}

void BridgeServer::connectScript() {
  if (!listening()) return;
  const owl::core::LocalAddress at{scriptAddress().host,
                                   static_cast<quint16>(script_.port)};
  const QString page = QStringLiteral("http://%1/connect").arg(at.text());
#ifdef Q_OS_ANDROID
  service_errand_.send([page] {
    QJniObject::callStaticMethod<void>(
        kService, "openPage", "(Landroid/content/Context;Ljava/lang/String;)V",
        androidContext().object(),
        QJniObject::fromString(page).object<jstring>());
  });
#else
  QDesktopServices::openUrl(QUrl(page));
#endif
}

QString BridgeServer::address() const {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  return listening() && prefs ? prefs->bridgeAddress() : QString();
}

void BridgeServer::update() {
  // The app is here because the tile was tapped, with none to answer it.
  if (tile_.takeOpened()) {
    opened_by_tile_ = true;
    if (owl::core::Preferences* const prefs =
            owl::core::Preferences::instance()) {
      prefs->setScriptBridge(true);
    }
  }
  // Each listener on its own: the script's as the settings say, the debug
  // bridge's while its token is set (the user, 2026-12-08: "independente").
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  const bool script = prefs && prefs->scriptBridge();
  if (script && !script_.host) {
    // A script that got past the token before must do it again.
    authorized_ = false;
    const owl::core::LocalAddress at = scriptAddress();
    listen(Surface::kScript, at.host, at.port, prefs->bridgeAddress());
  }
  if (!script && script_.host) close(Surface::kScript);
  if (!script) setError(QString());
  if (prefs && prefs->debugBridge() && !debugOverride()) {
    setDebugOverride(owl::core::drawSecret(),
                     owl::core::LocalAddress::draw().host);
    emit debugChanged();
  }
  const bool debug = debugOverride();
  if (debug && !debug_.host) {
    // Any free port.
    listen(Surface::kDebug, debugHost(), 0, debugOverrideState().token);
  }
  if (!debug && debug_.host) close(Surface::kDebug);
  updateService();
}

void BridgeServer::listen(Surface surface, const QString& host, quint16 port,
                          const QString& token) {
  Listener& on = listener(surface);
  on.host = std::make_unique<BridgeHost>(app_, surface, host, port, token);
  // What a host said as it was let go of still comes.
  const auto newest = [&on, turn = ++on.turn] {
    return on.host && turn == on.turn;
  };
  connect(on.host.get(), &BridgeHost::listening, this,
          [this, surface, newest](int at) {
            if (newest()) hostListens(surface, at);
          });
  connect(
      on.host.get(), &BridgeHost::failed, this,
      [this, surface, newest](BridgeHost::Trouble trouble, const QString& why) {
        if (newest()) hostFailed(surface, trouble, why);
      });
  // The notification tells of the script's requests alone.
  if (surface == Surface::kDebug) return;
  connect(on.host.get(), &BridgeHost::contacted, this,
          [this, newest](const QString& event) {
            if (newest()) contact(event);
          });
}

void BridgeServer::hostListens(Surface surface, int port) {
  Listener& on = listener(surface);
  on.port = port;
  if (surface == Surface::kScript) {
    // Not where: the address is what lets the script in.
    owl::core::applog::info(owl::core::applog::kBridge, "bridge: listening");
    setError(QString());
    emit stateChanged();
  } else {
    owl::core::applog::info(owl::core::applog::kBridge,
                            "bridge: debug bridge listening on {}:{}",
                            debugHost(), port);
    publishAgent(QStringLiteral("agent %1:%2 token=%3")
                     .arg(debugHost())
                     .arg(port)
                     .arg(debugOverrideState().token));
    setDebugError(QString());
    emit debugChanged();
  }
  updateService();
}

void BridgeServer::hostFailed(Surface surface, BridgeHost::Trouble trouble,
                              const QString& why) {
  const bool taken = trouble == BridgeHost::Trouble::kPort;
  owl::core::applog::warning(
      owl::core::applog::kBridge, "bridge: {} {}: {}",
      surface == Surface::kScript ? "the server" : "the debug bridge",
      taken ? "can't listen" : "has no protocol", why);
  // Tried again as the app comes back to the screen (update()).
  close(surface);
  const QString error =
      taken ? tr("Port %1 is taken (%2).").arg(port()).arg(why)
            : tr("The server's protocol didn't load (%1).").arg(why);
  if (surface == Surface::kDebug) {
    setDebugError(error);
    return;
  }
  from_tile_ = false;
  setError(error);
}

void BridgeServer::close(Surface surface) {
  Listener& off = listener(surface);
  const bool listened = off.port > 0;
  off.port = 0;
  off.host.reset();  // Now, so its port is free for the next.
  if (!listened) return;
  if (surface == Surface::kScript) {
    notify_timer_.stop();
    owl::core::applog::info(owl::core::applog::kBridge, "bridge: stopped");
    emit stateChanged();
  } else {
    owl::core::applog::info(owl::core::applog::kBridge,
                            "bridge: debug bridge stopped");
    publishAgent(QString());
    emit debugChanged();
  }
}

void BridgeServer::contact(const QString& event) {
  event_ = event;
  contact_ms_ = QDateTime::currentMSecsSinceEpoch();
  // What the status says for each event of the protocol (src/ts), and what
  // the event tells of the token: a table, not a ladder of ifs (the user,
  // 2026-12-07: "procure por pilhas de if e substitua por variant com
  // ponteiro de função ou lambda e array constexpr"). QT_TR_NOOP marks each
  // text for lupdate in this class's context, and tr() translates it below.
  // bridge.mts checks the token before the route, so a route's answer (a
  // 404 too) got past it; a bad request may be refused before it.
  enum class Token : std::uint8_t {
    kPast,    /**< The token was right. */
    kRefused, /**< A wrong token. */
    kUnknown, /**< Refused before the token was read, or failed. */
  };
  struct EventText {
    QLatin1StringView event;
    const char* text;
    Token token;
  };
  static constexpr auto kEventTexts = std::to_array<EventText>({
      {QLatin1StringView("connect"), QT_TR_NOOP("Connecting the script"),
       Token::kUnknown},
      {QLatin1StringView("status"), QT_TR_NOOP("Status checked"), Token::kPast},
      {QLatin1StringView("queued"), QT_TR_NOOP("Download received"),
       Token::kPast},
      {QLatin1StringView("progress"), QT_TR_NOOP("Progress checked"),
       Token::kPast},
      {QLatin1StringView("login"), QT_TR_NOOP("Board login received"),
       Token::kPast},
      {QLatin1StringView("log"), QT_TR_NOOP("Script log received"),
       Token::kPast},
      {QLatin1StringView("known"), QT_TR_NOOP("Page checked"), Token::kPast},
      {QLatin1StringView("cancelled"), QT_TR_NOOP("Downloads cancelled"),
       Token::kPast},
      {QLatin1StringView("unauthorized"), QT_TR_NOOP("Wrong address refused"),
       Token::kRefused},
      {QLatin1StringView("notFound"), QT_TR_NOOP("Unknown download or route"),
       Token::kPast},
      {QLatin1StringView("badRequest"), QT_TR_NOOP("Bad request refused"),
       Token::kUnknown},
  });
  const auto found = std::ranges::find_if(
      kEventTexts,
      [this](const EventText& row) { return event_ == row.event; });
  const bool known = found != kEventTexts.end();
  const Token token = known ? found->token : Token::kUnknown;
  if (token != Token::kUnknown) authorized_ = token == Token::kPast;
  QString text = known ? tr(found->text) : tr("A request failed");
  const int under_way = app_ ? app_->underWay() : 0;
  // Spelled out: the app has no translations yet, and tr()'s %n would read
  // "2 download(s)".
  if (under_way == 1) {
    text += QStringLiteral(" · ") + tr("1 download under way");
  } else if (under_way > 1) {
    text += QStringLiteral(" · ") + tr("%1 downloads under way").arg(under_way);
  }
  setStatus(text);
  schedulePush();
}

void BridgeServer::schedulePush() {
  // The newest text when it fires.
  if (notify_timer_.isActive()) return;
  const qint64 since = last_push_.isValid() ? last_push_.elapsed() : kNotifyMs;
  notify_timer_.start(static_cast<int>(std::max<qint64>(0, kNotifyMs - since)));
}

QString BridgeServer::notificationText() const {
  // The debug bridge's token is a secret of its own (CLAUDE.md, "A ponte de
  // debug"): never shown. Its listener alone says only that it is there.
  if (!listening() && debug_.port > 0) return tr("Debug bridge");
  if (authorized_) return status_;
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  const QString address = prefs ? prefs->bridgeAddress() : QString();
  if (address.isEmpty()) return status_;
  return status_ + QStringLiteral(" · ") + tr("Address %1").arg(address);
}

void BridgeServer::setStatus(const QString& text) {
  if (text == status_) return;
  status_ = text;
  emit statusChanged();
}

void BridgeServer::pushNotification() {
  last_push_.start();
  // Stopped meanwhile: the notification went with the service.
  if ((!listening() && debug_.port == 0) || !service_on_) return;
#ifdef Q_OS_ANDROID
  service_errand_.send(
      [texts = notificationTexts()] { tell<void>("update", kUpdate, *texts); });
#endif
}

#ifdef Q_OS_ANDROID
std::unique_ptr<const BridgeServer::NotificationTexts>
BridgeServer::notificationTexts() const {
  return std::make_unique<const NotificationTexts>(NotificationTexts{
      .title = tr("Image Board Helper server"),
      .text = notificationText(),
      .contact_ms = contact_ms_,
      .copy = tr("Copy address"),
      .address = address(),
      .close = tr("Close the app"),
      .off = listening() ? tr("Turn the server off") : QString(),
  });
}

template <typename T>
T BridgeServer::tell(const char* method, const char* signature,
                     const NotificationTexts& texts) {
  const QJniObject title = QJniObject::fromString(texts.title);
  const QJniObject text = QJniObject::fromString(texts.text);
  const QJniObject copy = QJniObject::fromString(texts.copy);
  const QJniObject address = QJniObject::fromString(texts.address);
  const QJniObject close = QJniObject::fromString(texts.close);
  const QJniObject off = QJniObject::fromString(texts.off);
  return QJniObject::callStaticMethod<T>(
      kService, method, signature, androidContext().object(),
      title.object<jstring>(), text.object<jstring>(),
      static_cast<jlong>(texts.contact_ms), copy.object<jstring>(),
      address.object<jstring>(), close.object<jstring>(),
      off.object<jstring>());
}
#endif

void BridgeServer::updateService() {
#ifdef Q_OS_ANDROID
  // While either listener is on: the debug bridge answers with the app in
  // the background too.
  if (!listening() && debug_.port == 0) {
    if (service_on_) {
      service_errand_.send([] {
        QJniObject::callStaticMethod<void>(kService, "stop",
                                           "(Landroid/content/Context;)V",
                                           androidContext().object());
      });
      service_on_ = false;
    }
    return;
  }
  // Android refuses a foreground service started from the background (unless
  // the tile was tapped, BridgeTile.kt): the next time the app is on screen
  // (update()). Asked again each time, in
  // case Android stopped it: running, it only gets its notification with the
  // text as it is now (BridgeService.kt).
  const bool active = qGuiApp->applicationState() == Qt::ApplicationActive;
  if (!std::exchange(from_tile_, false) && !active) {
    // The one running still takes its new text: with the script's server
    // switched off from the notification and the debug bridge on, it kept
    // the actions of a server gone, and the address to copy.
    if (service_on_) schedulePush();
    return;
  }
  // Its notification needs POST_NOTIFICATIONS (Android 13+).
  if (active) owl::android::notify::askForNotifications();
  service_on_ = true;  // Until Android says otherwise.
  owl::external::qt::async::run(
      service_errand_, this,
      [texts = notificationTexts()] {
        return tell<jboolean>("start", kStart, *texts) != JNI_FALSE;
      },
      [this](bool started) {
        // Both listeners may have stopped meanwhile, and the service after.
        service_on_ = started && (listening() || debug_.port > 0);
        if (std::exchange(opened_by_tile_, false) && started && listening()) {
          tile_.leave();
        }
        if (started) return;
        owl::core::applog::warning(
            owl::core::applog::kBridge,
            "bridge: Android refused the service; the port answers only while "
            "the app runs in front");
      });
#else
  // No service elsewhere.
  service_on_ = listening() || debug_.port > 0;
#endif
}

void BridgeServer::setDebugError(const QString& error) {
  if (error == debug_error_) return;
  debug_error_ = error;
  emit debugChanged();
}

void BridgeServer::setError(const QString& error) {
  if (error == error_) return;
  error_ = error;
  emit stateChanged();
}

}  // namespace owl::connection::bridge

#include "moc_bridgeserver.cpp"  // IWYU pragma: keep
