// SPDX-License-Identifier: BSD-3-Clause

#ifndef PREFERENCES_H
#define PREFERENCES_H

#include <owl/async/errand.h>
#include <owl/async/worker.h>
#include <qqmlregistration.h>

#include <QAnyStringView>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QVariant>
#include <optional>
#include <type_traits>

#include "screenlock.h"

class QJSEngine;
class QQmlEngine;

namespace owl::core {

/**
 * The settings panel's choices (README §5). Each is kept in QSettings under
 * `prefs/<name>` as it changes; a saved value the app doesn't know reads as
 * the default. main.cpp makes the one instance before the engine: C++ reads it
 * through instance() (PlayerSession, ReduceManager) and QML through the
 * singleton, which create() hands the same object to. The speed, "Show
 * hidden files" and the download quality stay where they were
 * (PlaybackControl, FileBrowser, DownloadManager); the panel binds to them.
 */
class Preferences : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  /** At start the playlist comes back, paused at its position. */
  Q_PROPERTY(bool resume READ resume WRITE setResume NOTIFY resumeChanged FINAL)
  /** A playing video keeps the screen on (paused, it sleeps as usual). */
  /**
   * The player's strip (StageStrip): the pictures and the videos glued to
   * each other, scrolled (Settings → Playback).
   */
  Q_PROPERTY(bool swipePages READ swipePages WRITE setSwipePages NOTIFY
                 swipePagesChanged FINAL)
  /** It goes sideways, not up and down (the player's button beside its own). */
  Q_PROPERTY(bool swipeSideways READ swipeSideways WRITE setSwipeSideways NOTIFY
                 swipeSidewaysChanged FINAL)
  /** A bar to drag at the lists' right edge (Settings → Appearance). */
  Q_PROPERTY(bool scrollBar READ scrollBar WRITE setScrollBar NOTIFY
                 scrollBarChanged FINAL)
  Q_PROPERTY(bool keepScreenOn READ keepScreenOn WRITE setKeepScreenOn NOTIFY
                 keepScreenOnChanged FINAL)
  /**
   * Leaving the app with a video playing goes on in a small window over the
   * other apps (PictureInPicture).
   */
  Q_PROPERTY(
      bool autoPictureInPicture READ autoPictureInPicture WRITE
          setAutoPictureInPicture NOTIFY autoPictureInPictureChanged FINAL)
  /** How long a hold opens the item menu: 0.4, 0.6 or 1.0 s only. */
  Q_PROPERTY(double holdSeconds READ holdSeconds WRITE setHoldSeconds NOTIFY
                 holdSecondsChanged FINAL)
  /**
   * A video past 1080p60 that opens (or was downloaded) offers a 1080p copy.
   */
  Q_PROPERTY(bool offerReduce READ offerReduce WRITE setOfferReduce NOTIFY
                 offerReduceChanged FINAL)
  Q_PROPERTY(ReduceDestination reduceDestination READ reduceDestination WRITE
                 setReduceDestination NOTIFY reduceDestinationChanged FINAL)
  /**
   * What holding a video's picture shows: its scenes one after another, or
   * the video itself, decoded and drawn on the GPU (2026-10-24); the video,
   * the Image Board Helper's way, since 2026-11-16 (the user's request).
   */
  Q_PROPERTY(HoldPreview holdPreview READ holdPreview WRITE setHoldPreview
                 NOTIFY holdPreviewChanged FINAL)
  /**
   * How a video in full screen fills the screen (Settings → Playback), and
   * whether the whole app takes the whole screen, the system bars hidden and
   * the camera's cutout used (Settings → Appearance): the user's requests of
   * 2026-11-25, for the whole app, not the player alone.
   */
  Q_PROPERTY(FullScreenFill fullScreenFill READ fullScreenFill WRITE
                 setFullScreenFill NOTIFY fullScreenFillChanged FINAL)
  Q_PROPERTY(bool immersive READ immersive WRITE setImmersive NOTIFY
                 immersiveChanged FINAL)
  /**
   * How much of their SafeArea margins the screens keep clear (a factor):
   * none while immersive (the bars are hidden, and what's left is the
   * camera's cutout, which the whole app runs under: FullScreen.kt), else
   * all. QML multiplies: a binding, so it follows the setting live.
   */
  Q_PROPERTY(double screenRoom READ screenRoom NOTIFY immersiveChanged FINAL)
  /**
   * A held picture's video plays with its sound (the Image Board Helper's
   * previewSound, the user's request of 2026-11-16); muted otherwise.
   */
  Q_PROPERTY(bool previewSound READ previewSound WRITE setPreviewSound NOTIFY
                 previewSoundChanged FINAL)
  /**
   * Every thumbnail (ThumbBlur.qml) and the player (BlurVeil.qml) blurred
   * past recognition, and every file's name shown as emoji (FileNames.qml),
   * to record or show the screen:
   * the command `blur on` (the user, 2026-12-26: "Adiciona um comando blur
   * on/off para borrar as thumbs", "borra os nomes dos arquivos também
   * subistitui por emojis"), Settings → Appearance and the lists' view menu.
   * Kept across a restart, so a reopened app shows nothing. On at once; off
   * only once the phone's lock opens (ScreenLock), whoever asks: until then,
   * and if it doesn't, it stays on.
   */
  Q_PROPERTY(bool blurThumbs READ blurThumbs WRITE setBlurThumbs NOTIFY
                 blurThumbsChanged FINAL)
  /**
   * The Vulkanic Ashes glass on the rail, Home's top line and the drawers
   * (the user's request of 2026-11-20), and the blur of what is behind it,
   * which costs the GPU a pass a frame: both in Settings → Appearance.
   */
  Q_PROPERTY(bool glass READ glass WRITE setGlass NOTIFY glassChanged FINAL)
  Q_PROPERTY(bool glassBlur READ glassBlur WRITE setGlassBlur NOTIFY
                 glassBlurChanged FINAL)
  /**
   * The lamp's light on the glass: its light, its sheen and its lit edges
   (the user, 2026-12-20: "Cria um toggle para desligar esse efeito de
   * iluminação também"), in
   * Settings → Appearance; the blur and the frosting stay without it.
   */
  Q_PROPERTY(bool glassLight READ glassLight WRITE setGlassLight NOTIFY
                 glassLightChanged FINAL)
  /**
   * The interface's sounds (UiSounds; the user, 2026-12-23): a click on the
   * buttons and a short sound at each step, forward or back.
   * Settings → Appearance.
   */
  Q_PROPERTY(bool uiSounds READ uiSounds WRITE setUiSounds NOTIFY
                 uiSoundsChanged FINAL)
  /**
   * How much of what is behind shows through every glass panel, from 0
   * (none) to 0.8, in steps of 0.05: Settings → Appearance's slider (the
   * user's request of 2026-11-23). GlassSurface's tint is 1 less this.
   */
  Q_PROPERTY(double glassTransparency READ glassTransparency WRITE
                 setGlassTransparency NOTIFY glassTransparencyChanged FINAL)
  /**
   * The playback controls over the video: the full-width bar, or a floating
   * rounded panel off the edges, Haruna's (the user's request of
   * 2026-11-16).
   * The app's colours (Colors): the dark half, the light one, the
   * system's, or the dark one in neon or with no colour (the user's request of
   * 2026-11-23: "cria um modo claro"; Settings → Appearance → Theme).
   */
  Q_PROPERTY(Theme theme READ theme WRITE setTheme NOTIFY themeChanged FINAL)
  /**
   * How much louder than the file the player plays, in dB, from 0 (as it
   * is) to kMaxSoundBoost, by whole ones (the user, 2026-12-23: "faz o app
   * amplificar um pouco o som", "uma barrinha de amplificação nas
   * configurações"); a limiter keeps it from clipping (soundboost.h).
   */
  Q_PROPERTY(double soundBoost READ soundBoost WRITE setSoundBoost NOTIFY
                 soundBoostChanged FINAL)
  Q_PROPERTY(ControlsStyle controlsStyle READ controlsStyle WRITE
                 setControlsStyle NOTIFY controlsStyleChanged FINAL)
  /**
   * The thumbnails made from now on small, in ASTC 6x6 (on, the default: the
   * user, 2026-12-24), or in 4x4, sharper and up to twice the size
   * (ThumbService::setCompress()).
   */
  Q_PROPERTY(bool compressThumbs READ compressThumbs WRITE setCompressThumbs
                 NOTIFY compressThumbsChanged FINAL)
  /**
   * "system" (the phone's language, the default since 2026-11-28), "en" or
   * "pt_BR": the language of the app's texts (AppTranslator, which resolves
   * "system" and switches them live on languageChanged).
   */
  Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY
                 languageChanged FINAL)
  /**
   * The least level the app's log writes: "debug", "info", "warning" or
   * "error" (src/core/applog), or "off" for no log at all. Starts at the
   * build's (debug in a Debug build, else info); changed in Settings → Log.
   */
  Q_PROPERTY(QString logLevel READ logLevel WRITE setLogLevel NOTIFY
                 logLevelChanged FINAL)
  /**
   * Whether the app writes its log at all: Settings → Log's switch (the
   * user, 2026-12-18: "um toggle nas configurações que é para o app gerar
   * log ou não e salva"). Off is logLevel "off"; on goes back to the last
   * level picked other than off (info the first time).
   */
  Q_PROPERTY(
      bool appLog READ appLog WRITE setAppLog NOTIFY logLevelChanged FINAL)
  /**
   * Whether the log the userscript sends (`POST /v1/log`) enters the app's;
   * off by default (the same request: "se é para receber ou não o log do
   * script"). Off, its lines are dropped as they arrive.
   */
  Q_PROPERTY(bool scriptLog READ scriptLog WRITE setScriptLog NOTIFY
                 scriptLogChanged FINAL)
  /**
   * Whether what Android logs of the app joins its log (Logcat; the user,
   * 2026-12-22: "faz o log capturar, se possível, o logcat do Android");
   * on by default, while the log itself is.
   */
  Q_PROPERTY(bool captureLogcat READ captureLogcat WRITE setCaptureLogcat NOTIFY
                 captureLogcatChanged FINAL)
  /**
   * Image Board Helper's server (ScriptBridge): off by
   * default; switched on, it draws the address if there is none yet.
   */
  Q_PROPERTY(bool scriptBridge READ scriptBridge WRITE setScriptBridge NOTIFY
                 scriptBridgeChanged FINAL)
  /**
   * The debug bridge for agents (BridgeServer's other server), switched on in
   * the settings (the user, 2026-12-23: "adiciona um toggle no menu para
   * ligar ou desligar esse servidor de debug"); off by default. Its token is
   * never kept.
   */
  Q_PROPERTY(bool debugBridge READ debugBridge WRITE setDebugBridge NOTIFY
                 debugBridgeChanged FINAL)
  /**
   * Where the script's server is, an address of the phone's own and a port
   * ("127.4.52.9:41234"), typed into the userscript in place of a token (the
   * user, 2026-12-23: "em vez de ser um token, ser um endereço de IP e uma
   * porta mesmo"). Drawn as the server is first switched on, empty until
   * then. It is the secret too: each request brings it back as
   * `Authorization: Bearer <address>`, which a page can't send. So it is
   * never in the log.
   */
  Q_PROPERTY(QString bridgeAddress READ bridgeAddress NOTIFY
                 bridgeAddressChanged FINAL)

 public:
  /** Where a 1080p copy goes; the numbers are saved. */
  enum ReduceDestination {
    AskEachTime = 0,
    Beside = 1,
    Replace = 2,
    OwnFolder = 3,
  };
  Q_ENUM(ReduceDestination)

  /** The numbers are saved. */
  enum HoldPreview {
    Slides = 0,
    Play = 1,
  };
  Q_ENUM(HoldPreview)

  /** framepacing::FillMode's values, in the same order. */
  enum FullScreenFill {
    WholeVideo, /**< Never cropped: bars where the shapes differ. */
    NearShape,  /**< Cropped when the shapes differ by 12 % at most. */
    AlwaysFill, /**< Cropped to fill, whatever the shape. */
  };
  Q_ENUM(FullScreenFill)

  /** The numbers are saved. */
  enum Theme {
    Dark,
    Light,
    System,
    /**
     * The dark one with neon where the light is (the user, 2026-12-23:
     * "Deixa como um tema"): what has played and the windows' glow.
     */
    ViceCity,
    /**
     * The dark one with no colour: black, white and greys, the player's
     * icons too (the user, 2026-12-23: "tambem um tema monocromatico preto
     * e branco e cinza"). Errors and warnings keep theirs.
     */
    Monochrome,
  };
  Q_ENUM(Theme)

  enum ControlsStyle {
    Bar = 0,
    Floating = 1,
  };
  Q_ENUM(ControlsStyle)

  /**
   * No default for parent: QML makes a default-constructible singleton
   * itself and never calls create() (checked 2026-11-18, Qt 6.11: the
   * settings panel then changed an instance of its own, and C++ never heard).
   */
  explicit Preferences(QObject* parent,
                       owl::android::app::ScreenLock::Asker asker = nullptr);
  ~Preferences() override;
  Preferences(const Preferences&) = delete;
  Preferences& operator=(const Preferences&) = delete;

  /** The one made last (main()'s); null when none is alive. */
  static Preferences* instance();
  /** QML's singleton: main()'s instance, which stays C++'s to delete. */
  static Preferences* create(QQmlEngine* engine, QJSEngine* script_engine);

  bool resume() const { return resume_; }
  void setResume(bool resume);
  bool swipePages() const { return swipe_pages_; }
  bool swipeSideways() const { return swipe_sideways_; }
  bool scrollBar() const { return scroll_bar_; }
  bool keepScreenOn() const { return keep_screen_on_; }
  bool autoPictureInPicture() const { return auto_picture_in_picture_; }
  void setSwipePages(bool pages);
  void setSwipeSideways(bool sideways);
  void setScrollBar(bool shown);
  void setKeepScreenOn(bool keep);
  void setAutoPictureInPicture(bool automatic);
  double holdSeconds() const { return hold_seconds_; }
  void setHoldSeconds(double seconds);
  bool offerReduce() const { return offer_reduce_; }
  void setOfferReduce(bool offer);
  ReduceDestination reduceDestination() const { return reduce_destination_; }
  void setReduceDestination(ReduceDestination destination);
  HoldPreview holdPreview() const { return hold_preview_; }
  void setHoldPreview(HoldPreview preview);
  FullScreenFill fullScreenFill() const { return full_screen_fill_; }
  void setFullScreenFill(FullScreenFill fill);
  bool immersive() const { return immersive_; }
  double screenRoom() const { return immersive_ ? 0.0 : 1.0; }
  void setImmersive(bool edges);
  bool previewSound() const { return preview_sound_; }
  void setPreviewSound(bool sound);
  bool blurThumbs() const { return blur_thumbs_; }
  void setBlurThumbs(bool blur);
  bool glass() const { return glass_; }
  void setGlass(bool glass);
  bool glassBlur() const { return glass_blur_; }
  void setGlassBlur(bool blur);
  bool glassLight() const { return glass_light_; }
  void setGlassLight(bool light);
  bool uiSounds() const { return ui_sounds_; }
  void setUiSounds(bool on);
  double glassTransparency() const { return glass_transparency_; }
  /** Clamped to 0…0.8 and rounded to 0.05. */
  void setGlassTransparency(double transparency);
  Theme theme() const { return theme_; }
  void setTheme(Theme theme);
  static constexpr double kMaxSoundBoost = 12;
  double soundBoost() const { return sound_boost_; }
  void setSoundBoost(double decibels);
  ControlsStyle controlsStyle() const { return controls_style_; }
  void setControlsStyle(ControlsStyle style);
  bool compressThumbs() const { return compress_thumbs_; }
  void setCompressThumbs(bool compress);
  /**
   * Whether a held picture plays its video: Play picked, and the main video
   * not playing (it keeps the hardware decoder; the drawers pause it as they
   * open, so a hold there finds it paused).
   */
  bool previewPlays(bool main_playing) const {
    return hold_preview_ == Play && !main_playing;
  }
  QString language() const { return language_; }
  void setLanguage(const QString& language);
  QString logLevel() const { return log_level_; }
  void setLogLevel(const QString& level);
  bool appLog() const { return log_level_ != QStringLiteral("off"); }
  void setAppLog(bool on);
  bool captureLogcat() const { return capture_logcat_; }
  void setCaptureLogcat(bool on);
  bool scriptLog() const { return script_log_; }
  void setScriptLog(bool on);
  bool debugBridge() const { return debug_bridge_; }
  void setDebugBridge(bool on);
  bool scriptBridge() const { return script_bridge_; }
  void setScriptBridge(bool on);
  QString bridgeAddress() const { return bridge_address_; }
  /**
   * An address in place of the old one, where nothing answers any more (the
   * userscript needs the new one).
   */
  Q_INVOKABLE void newBridgeAddress();
  /**
   * Whether the Qt window goes to its full screen state: in the player's
   * full screen, and on Android always while immersive() (2026-11-28): Qt's
   * showNormal() there shows the system bars and keeps room for the camera
   * again, undoing FullScreen.kt.
   */
  Q_INVOKABLE bool windowFullScreen(bool player_full_screen) const;

  /** Whether seconds is one of the hold times the panel offers. */
  static bool isHoldChoice(double seconds);

  /** Until every change made so far is on the disk. */
  void flushSettings() { writer_.flush(); }
  /** Whether the settings' writer thread has run (for the tests). */
  [[nodiscard]] bool settingsWriterRan() const { return writer_.running(); }

 signals:
  void resumeChanged();
  void swipePagesChanged();
  void swipeSidewaysChanged();
  void scrollBarChanged();
  void keepScreenOnChanged();
  void autoPictureInPictureChanged();
  void holdSecondsChanged();
  void offerReduceChanged();
  void reduceDestinationChanged();
  void holdPreviewChanged();
  void fullScreenFillChanged();
  void immersiveChanged();
  void previewSoundChanged();
  void blurThumbsChanged();
  void glassChanged();
  void glassBlurChanged();
  void glassLightChanged();
  void uiSoundsChanged();
  void glassTransparencyChanged();
  void themeChanged();
  void soundBoostChanged();
  void controlsStyleChanged();
  void compressThumbsChanged();
  void languageChanged();
  void logLevelChanged();
  void scriptLogChanged();
  void captureLogcatChanged();
  void debugBridgeChanged();
  void scriptBridgeChanged();
  void bridgeAddressChanged();

 private:
  /**
   * Takes the language from Android's "App languages", tag being
   * applocale::chosen()'s: none (off Android) and a language the app doesn't
   * have change nothing.
   */
  void adoptAppLocale(const std::optional<QString>& tag);
  /** field = value, kept under key; false when it was that already. */
  template <typename T>
  bool store(T& field, const T& value, QAnyStringView key) {
    if (field == value) return false;
    field = value;
    // As a number: QSettings would keep an enum as a serialized QVariant.
    QVariant stored;
    if constexpr (std::is_enum_v<T>) {
      stored = static_cast<int>(value);
    } else {
      stored = QVariant::fromValue(value);
    }
    // Written and synced on the writer, not the GUI thread (the user,
    // 2026-12-14: "passa ... as configurações pro Worker"): a QSettings of
    // its own there, in the order the changes came.
    writer_.post([key = key.toString(), stored = std::move(stored)] {
      QSettings settings;
      settings.beginGroup(QStringLiteral("prefs"));
      settings.setValue(key, stored);
      settings.sync();
    });
    return true;
  }

  QSettings settings_; /**< Read once, at the start; never written. */
  bool resume_ = true;
  bool swipe_pages_ = true;
  bool swipe_sideways_ = false;
  bool scroll_bar_ = false;
  bool keep_screen_on_ = true;
  bool auto_picture_in_picture_ = true;
  double hold_seconds_ = 0.6;
  bool offer_reduce_ = true;
  ReduceDestination reduce_destination_ = AskEachTime;
  HoldPreview hold_preview_ = Play;
  FullScreenFill full_screen_fill_ = NearShape;
  bool immersive_ = true;
  bool preview_sound_ = false;
  bool blur_thumbs_ = false;
  bool glass_ = true;
  bool glass_blur_ = true;
  bool glass_light_ = true;
  bool ui_sounds_ = true;
  double glass_transparency_ = 0.2;
  Theme theme_ = Dark;
  double sound_boost_ = 6;
  ControlsStyle controls_style_ = Bar;
  bool compress_thumbs_ = true;
  QString language_;
  QString log_level_;
  QString log_level_on_; /**< The last level other than off (appLog). */
  bool script_log_ = false;
  bool capture_logcat_ = true;
  bool debug_bridge_ = false;
  bool script_bridge_ = false;
  QString bridge_address_;
  /**
   * Writes the changes (store()). Destroyed before what is above, once it
   * has written what is queued.
   */
  owl::async::Worker writer_{"preferences"};
  /**
   * What Android is told and asked of the language, in that order: each is
   * another process's to answer.
   */
  owl::async::Errand locale_errand_{"app-language"};
  /** What blurThumbs asks before it goes off. */
  owl::android::app::ScreenLock lock_;
};

// QML's singleton must be main()'s, through create() (the constructor above).
static_assert(!std::is_default_constructible_v<Preferences>);

}  // namespace owl::core

#endif  // PREFERENCES_H
