// SPDX-License-Identifier: BSD-3-Clause

#include "preferences.h"

#include <owl/external/qt/async/async.h>

#include <QCoreApplication>
#include <QGuiApplication>
#include <QJSEngine>
#include <QLatin1Char>
#include <QLatin1StringView>
#include <QRandomGenerator>
#include <QtGlobal>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>

#include "applocale.h"
#include "enumor.h"

namespace owl::core {

namespace {

/** The log levels the settings keep (src/core/applog). */
bool isLogLevel(const QString& level) {
  // "off": no log at all (the user, 2026-12-14: "Nao tem opção pra
  // desligar o log que consome processador").
  return level == QStringLiteral("off") || level == QStringLiteral("debug") ||
         level == QStringLiteral("info") ||
         level == QStringLiteral("warning") || level == QStringLiteral("error");
}

/**
 * The log's level until the user picks one: off, in every build (the user,
 * 2026-12-16: "deixa o log do app e do script desligado por padrao"; until
 * then debug in a Debug build, else info). The log window switches it on.
 */
QString defaultLogLevel() { return QStringLiteral("off"); }

/** The panel's hold times (README §5). */
constexpr std::array kHoldChoices{0.4, 0.6, 1.0};
constexpr double kDefaultHold = 0.6;
/** The glass's transparency: past 0.8 a panel's text is hard to read. */
constexpr double kMaxGlassTransparency = 0.8;
constexpr double kDefaultGlassTransparency = 0.2;

double glassTransparencyStep(double transparency) {
  const double clamped = std::clamp(transparency, 0.0, kMaxGlassTransparency);
  return std::round(clamped * 20) / 20;
}

/** Twice the samples: louder to the ear, with little for the limiter. */
constexpr double kDefaultSoundBoost = 6;

double soundBoostStep(double decibels) {
  return std::round(std::clamp(decibels, 0.0, Preferences::kMaxSoundBoost));
}

/**
 * "system": the phone's language, the default (the user's request of
 * 2026-11-28).
 */
constexpr QLatin1StringView kSystem("system");
constexpr QLatin1StringView kEnglish("en");
constexpr QLatin1StringView kPortuguese("pt_BR");

Preferences* g_instance = nullptr;

/**
 * ScriptBridge's token: 8 characters from the system's secure source, short
 * enough to type into the script (the user's request of 2026-11-18), from
 * letters and digits none of which another could be taken for (no 0 O 1 l I).
 * 57^8, about 1e14 tokens: a page can send the server requests but can't read
 * the answers, and guessing this many one request at a time takes millennia.
 */
QString makeToken() {
  constexpr std::string_view kAlphabet =
      "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
  constexpr int kLength = 8;
  QString token;
  token.reserve(kLength);
  for (int i = 0; i < kLength; ++i) {
    // bounded() draws without modulo bias.
    token.append(QLatin1Char(kAlphabet[QRandomGenerator::system()->bounded(
        static_cast<quint32>(kAlphabet.size()))]));
  }
  return token;
}

}  // namespace

Preferences::Preferences(QObject* parent) : QObject(parent) {
  settings_.beginGroup(QStringLiteral("prefs"));
  resume_ = settings_.value("resume", true).toBool();
  keep_screen_on_ = settings_.value("keepScreenOn", true).toBool();
  const double hold = settings_.value("holdSeconds", kDefaultHold).toDouble();
  hold_seconds_ = isHoldChoice(hold) ? hold : kDefaultHold;
  offer_reduce_ = settings_.value("offerReduce", true).toBool();
  reduce_destination_ = enumOr(
      settings_.value("reduceDestination", AskEachTime).toInt(), AskEachTime);
  hold_preview_ = enumOr(settings_.value("holdPreview", Play).toInt(), Play);
  full_screen_fill_ =
      enumOr(settings_.value("fullScreenFill", NearShape).toInt(), NearShape);
  immersive_ = settings_.value("immersive", true).toBool();
  preview_sound_ = settings_.value("previewSound", false).toBool();
  glass_ = settings_.value("glass", true).toBool();
  glass_blur_ = settings_.value("glassBlur", true).toBool();
  glass_light_ = settings_.value("glassLight", true).toBool();
  ui_sounds_ = settings_.value("uiSounds", true).toBool();
  glass_transparency_ = glassTransparencyStep(
      settings_.value("glassTransparency", kDefaultGlassTransparency)
          .toDouble());
  theme_ = enumOr(settings_.value("theme", Dark).toInt(), Dark);
  sound_boost_ = soundBoostStep(
      settings_.value("soundBoost", kDefaultSoundBoost).toDouble());
  controls_style_ = enumOr(settings_.value("controlsStyle", Bar).toInt(), Bar);
  compress_thumbs_ = settings_.value("compressThumbs", true).toBool();
  const QString language = settings_.value("language", kSystem).toString();
  language_ = language == kEnglish || language == kPortuguese
                  ? language
                  : QString(kSystem);
  log_level_ = settings_.value("logLevel", defaultLogLevel()).toString();
  if (!isLogLevel(log_level_)) log_level_ = defaultLogLevel();
  log_level_on_ =
      settings_.value("logLevelOn", QStringLiteral("info")).toString();
  if (!isLogLevel(log_level_on_) || log_level_on_ == QStringLiteral("off"))
    log_level_on_ = QStringLiteral("info");
  script_log_ = settings_.value("scriptLog", false).toBool();
  capture_logcat_ = settings_.value("captureLogcat", true).toBool();
  // Android's "App languages" (the system's App info) wins: it may have been
  // changed there while the app was closed, or while it was in the
  // background.
  // Waited for only here, before the first screen, which is written in it.
  adoptAppLocale(owl::android::app::applocale::chosen());
  if (const auto* app =
          qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
    connect(app, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
              if (state != Qt::ApplicationActive) return;
              owl::external::qt::async::run(
                  locale_errand_, this, &owl::android::app::applocale::chosen,
                  [this, asked = language_](const std::optional<QString>& tag) {
                    // One picked in the app since is the newer choice.
                    if (language_ == asked) adoptAppLocale(tag);
                  });
            });
  }
  script_bridge_ = settings_.value("scriptBridge", false).toBool();
  bridge_token_ = settings_.value("bridgeToken").toString();
  // On with no token (a settings file edited by hand): one is made now.
  if (script_bridge_ && bridge_token_.isEmpty()) newBridgeToken();
  g_instance = this;
}

Preferences::~Preferences() {
  if (g_instance == this) g_instance = nullptr;
}

Preferences* Preferences::instance() { return g_instance; }

Preferences* Preferences::create(QQmlEngine* /*engine*/,
                                 QJSEngine* /*script_engine*/) {
  Q_ASSERT(g_instance);
  QJSEngine::setObjectOwnership(g_instance, QJSEngine::CppOwnership);
  return g_instance;
}

bool Preferences::isHoldChoice(double seconds) {
  return std::ranges::any_of(kHoldChoices, [seconds](double choice) {
    return qFuzzyCompare(seconds, choice);
  });
}

void Preferences::setResume(bool resume) {
  if (store(resume_, resume, "resume")) emit resumeChanged();
}

void Preferences::setKeepScreenOn(bool keep) {
  if (store(keep_screen_on_, keep, "keepScreenOn")) emit keepScreenOnChanged();
}

void Preferences::setHoldSeconds(double seconds) {
  if (!isHoldChoice(seconds)) return;
  // The choice itself, not 0.6000000001 from a slider or JavaScript.
  const auto choice =
      std::ranges::find_if(kHoldChoices, [seconds](double candidate) {
        return qFuzzyCompare(seconds, candidate);
      });
  if (store(hold_seconds_, *choice, "holdSeconds")) emit holdSecondsChanged();
}

void Preferences::setOfferReduce(bool offer) {
  if (store(offer_reduce_, offer, "offerReduce")) emit offerReduceChanged();
}

void Preferences::setReduceDestination(ReduceDestination destination) {
  if (destination < AskEachTime || destination > OwnFolder) return;
  if (store(reduce_destination_, destination, "reduceDestination")) {
    emit reduceDestinationChanged();
  }
}

void Preferences::setTheme(Theme theme) {
  if (enumOr(theme, Dark) != theme) return;
  if (store(theme_, theme, "theme")) emit themeChanged();
}

void Preferences::setSoundBoost(double decibels) {
  if (store(sound_boost_, soundBoostStep(decibels), "soundBoost")) {
    emit soundBoostChanged();
  }
}

void Preferences::setControlsStyle(ControlsStyle style) {
  if (style != Bar && style != Floating) return;
  if (store(controls_style_, style, "controlsStyle")) {
    emit controlsStyleChanged();
  }
}

void Preferences::setFullScreenFill(FullScreenFill fill) {
  if (fill != WholeVideo && fill != NearShape && fill != AlwaysFill) return;
  if (store(full_screen_fill_, fill, "fullScreenFill")) {
    emit fullScreenFillChanged();
  }
}

void Preferences::setImmersive(bool on) {
  if (store(immersive_, on, "immersive")) emit immersiveChanged();
}

bool Preferences::windowFullScreen(bool player_full_screen) const {
#ifdef Q_OS_ANDROID
  return player_full_screen || immersive_;
#else
  // Elsewhere (Termux:X11, the tests' window) the player's alone.
  return player_full_screen;
#endif
}

void Preferences::setHoldPreview(HoldPreview preview) {
  if (preview != Slides && preview != Play) return;
  if (store(hold_preview_, preview, "holdPreview")) emit holdPreviewChanged();
}

void Preferences::setPreviewSound(bool sound) {
  if (store(preview_sound_, sound, "previewSound")) emit previewSoundChanged();
}

void Preferences::setGlass(bool glass) {
  if (store(glass_, glass, "glass")) emit glassChanged();
}

void Preferences::setGlassBlur(bool blur) {
  if (store(glass_blur_, blur, "glassBlur")) emit glassBlurChanged();
}

void Preferences::setGlassLight(bool light) {
  if (store(glass_light_, light, "glassLight")) emit glassLightChanged();
}

void Preferences::setUiSounds(bool on) {
  if (store(ui_sounds_, on, "uiSounds")) emit uiSoundsChanged();
}

void Preferences::setGlassTransparency(double transparency) {
  if (store(glass_transparency_, glassTransparencyStep(transparency),
            "glassTransparency")) {
    emit glassTransparencyChanged();
  }
}

void Preferences::setCompressThumbs(bool compress) {
  if (store(compress_thumbs_, compress, "compressThumbs")) {
    emit compressThumbsChanged();
  }
}

void Preferences::setLanguage(const QString& language) {
  if (language != kSystem && language != kEnglish && language != kPortuguese) {
    return;
  }
  if (store(language_, language, "language")) {
    // The same choice in the system's App info, where "" is its System
    // default.
    locale_errand_.send([tag = language == kPortuguese ? QStringLiteral("pt-BR")
                               : language == kEnglish  ? QStringLiteral("en")
                                                       : QString()] {
      owl::android::app::applocale::choose(tag);
    });
    emit languageChanged();
  }
}

void Preferences::setLogLevel(const QString& level) {
  if (!isLogLevel(level)) return;
  // A level on is the one appLog's switch goes back to.
  if (level != QStringLiteral("off"))
    static_cast<void>(store(log_level_on_, level, "logLevelOn"));
  if (store(log_level_, level, "logLevel")) emit logLevelChanged();
}

void Preferences::setAppLog(bool on) {
  setLogLevel(on ? log_level_on_ : QStringLiteral("off"));
}

void Preferences::setCaptureLogcat(bool on) {
  if (store(capture_logcat_, on, "captureLogcat")) emit captureLogcatChanged();
}

void Preferences::setScriptLog(bool on) {
  if (store(script_log_, on, "scriptLog")) emit scriptLogChanged();
}

void Preferences::adoptAppLocale(const std::optional<QString>& tag) {
  if (!tag) return;
  // Its System default is the app's "system"; a tag the app has no language
  // for changes nothing.
  const QString language = tag->isEmpty()
                               ? QString(kSystem)
                               : owl::android::app::applocale::languageOf(*tag);
  if (!language.isEmpty() && store(language_, language, "language")) {
    emit languageChanged();
  }
}

void Preferences::setScriptBridge(bool on) {
  if (on && bridge_token_.isEmpty()) newBridgeToken();
  if (store(script_bridge_, on, "scriptBridge")) emit scriptBridgeChanged();
}

void Preferences::newBridgeToken() {
  if (store(bridge_token_, makeToken(), "bridgeToken")) {
    emit bridgeTokenChanged();
  }
}

}  // namespace owl::core

#include "moc_preferences.cpp"  // IWYU pragma: keep
