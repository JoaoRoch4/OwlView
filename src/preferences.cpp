// SPDX-License-Identifier: BSD-3-Clause

#include "preferences.h"

#include <QByteArray>
#include <QJSEngine>
#include <QLatin1StringView>
#include <QRandomGenerator>
#include <QtGlobal>
#include <algorithm>
#include <array>

#include "enumor.h"

namespace {

// The panel's hold times (README §5).
constexpr std::array kHoldChoices{0.4, 0.6, 1.0};
constexpr double kDefaultHold = 0.6;
constexpr QLatin1StringView kEnglish("en");
constexpr QLatin1StringView kPortuguese("pt_BR");

Preferences* g_instance = nullptr;

// ScriptBridge's token: 32 bytes from the system's secure source, as unpadded
// base64url (43 characters a header and a copy and paste take as they are).
QString makeToken() {
  constexpr int kBytes = 32;
  QByteArray bytes;
  bytes.reserve(kBytes);
  for (int i = 0; i < kBytes; ++i) {
    bytes.append(static_cast<char>(QRandomGenerator::system()->bounded(256)));
  }
  return QString::fromLatin1(bytes.toBase64(QByteArray::Base64UrlEncoding |
                                            QByteArray::OmitTrailingEquals));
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
  preview_sound_ = settings_.value("previewSound", false).toBool();
  controls_style_ = enumOr(settings_.value("controlsStyle", Bar).toInt(), Bar);
  const QString language = settings_.value("language", kEnglish).toString();
  language_ = language == kPortuguese ? kPortuguese : kEnglish;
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

void Preferences::setControlsStyle(ControlsStyle style) {
  if (style != Bar && style != Floating) return;
  if (store(controls_style_, style, "controlsStyle")) {
    emit controlsStyleChanged();
  }
}

void Preferences::setHoldPreview(HoldPreview preview) {
  if (preview != Slides && preview != Play) return;
  if (store(hold_preview_, preview, "holdPreview")) emit holdPreviewChanged();
}

void Preferences::setPreviewSound(bool sound) {
  if (store(preview_sound_, sound, "previewSound")) emit previewSoundChanged();
}

void Preferences::setLanguage(const QString& language) {
  if (language != kEnglish && language != kPortuguese) return;
  if (store(language_, language, "language")) emit languageChanged();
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

#include "moc_preferences.cpp"  // IWYU pragma: keep
