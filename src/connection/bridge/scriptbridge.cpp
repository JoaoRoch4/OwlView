// SPDX-License-Identifier: BSD-3-Clause

#include "scriptbridge.h"

#include <QCoreApplication>
#include <QJSEngine>
#include <QJSValue>
#include <QSet>
#include <QString>
#include <QUrl>
#include <memory>
#include <optional>

// saveLogin() keeps the boards' logins on every platform: the X11 build
// broke on 2026-12-10 with this include inside the #ifdef below.
#include "boardlogins.h"
#include "knownposts.h"
#include "posttags.h"

#ifdef Q_OS_ANDROID
#include <QJniObject>

#include "addresses.h"
#endif

namespace owl::connection::bridge {

namespace {

/** The APK's version name on Android; elsewhere the application's version. */
QString appVersion() {
#ifdef Q_OS_ANDROID
  const QJniObject context(
      QNativeInterface::QAndroidApplication::context().object());
  QString name =
      QJniObject::callStaticObjectMethod(
          OWL_JNI_CLASS("BridgeService"), "versionName",
          "(Landroid/content/Context;)Ljava/lang/String;", context.object())
          .toString();
  if (!name.isEmpty()) return name;
#endif
  return QCoreApplication::applicationVersion();
}

/** The contract's AppJobStatus. */
QString jobStatus(owl::jobs::DownloadManager::Status status) {
  switch (status) {
    case owl::jobs::DownloadManager::Queued:
      return QStringLiteral("queued");
    case owl::jobs::DownloadManager::Running:
      return QStringLiteral("running");
    case owl::jobs::DownloadManager::Done:
      return QStringLiteral("done");
    case owl::jobs::DownloadManager::Failed:
      return QStringLiteral("failed");
    case owl::jobs::DownloadManager::Cancelled:
      return QStringLiteral("cancelled");
    // The contract has no pause: the script follows it as waiting until it
    // goes on (combined with the script-bridge's session, 2026-11-18).
    case owl::jobs::DownloadManager::Paused:
      return QStringLiteral("queued");
  }
  return QStringLiteral("failed");
}

/**
 * The contract's AppDownloadState.reduce.status: waiting until the video is
 * measured, fits when it needs no conversion, else the conversion's.
 */
QString conversionStatus(
    const owl::jobs::ReduceManager::Conversion& conversion) {
  switch (conversion.stage) {
    case owl::jobs::ReduceManager::Conversion::kMeasuring:
      return QStringLiteral("waiting");
    case owl::jobs::ReduceManager::Conversion::kFits:
      return QStringLiteral("fits");
    case owl::jobs::ReduceManager::Conversion::kConverting:
      break;
  }
  switch (conversion.status) {
    case owl::jobs::ReduceManager::Queued:
      return QStringLiteral("queued");
    case owl::jobs::ReduceManager::Running:
      return QStringLiteral("running");
    case owl::jobs::ReduceManager::Done:
      return QStringLiteral("done");
    case owl::jobs::ReduceManager::Failed:
      return QStringLiteral("failed");
    case owl::jobs::ReduceManager::Cancelled:
      return QStringLiteral("cancelled");
  }
  return QStringLiteral("failed");
}

/**
 * What the protocol asks (src/ts/app.d.ts), answered from the managers the
 * bridge holds. No Q_OBJECT of its own: its invokables are BridgeApp's,
 * called through the virtual table.
 */
class ManagerApp : public BridgeApp {
 public:
  explicit ManagerApp(ScriptBridge* bridge)
      : BridgeApp(bridge), bridge_(bridge), version_(appVersion()) {}

  QString version() const override { return version_; }

  /** The debug part only in the debug app, with the debug bridge on. */
  QObject* debug() const override {
    if (!DebugBridge::available() || !BridgeServer::debugOverride()) {
      return nullptr;
    }
    return bridge_->debug();
  }

  int queueDownload(const QString& url, const QString& referer,
                    const QString& title, bool reduce, const QString& postUrl,
                    const QString& postJson) override {
    owl::jobs::DownloadManager* downloads = bridge_->downloads();
    if (!downloads) return 0;
    // The protocol wrote it as gallery-dl would: read as its .json is.
    const int id =
        downloads->queueScriptPost(QUrl(url), QUrl(referer), title, reduce,
                                   QUrl(postUrl), postJson.toUtf8());
    if (id > 0) asked_.insert(id);
    return id;
  }

  int saveLogin(const QString& site, const QString& apiKey,
                const QString& cookie) override {
    owl::connection::gallery::BoardLogins* logins =
        owl::connection::gallery::BoardLogins::instance();
    if (!logins) return 0;
    // Each setter keeps the old value for a text that isn't one.
    int kept = 0;
    if (!apiKey.isEmpty() && logins->setApiKey(site, apiKey)) kept |= 1;
    if (!cookie.isEmpty() && logins->setCookie(site, cookie)) kept |= 2;
    return kept;
  }

  QString knownPost(const QString& site, const QString& id,
                    const QString& md5) override {
    const QUrl page = owl::library::post::postUrlFor(site, id);
    if (page.isEmpty()) return QStringLiteral("none");
    const owl::jobs::DownloadManager* downloads = bridge_->downloads();
    // Made on the first page asked: its worker thread and the read of the
    // database wait until the script asks.
    if (!known_) known_ = std::make_unique<KnownPosts>();
    return known_->of(
        page, downloads ? downloads->postStatus(page) : std::nullopt, md5);
  }

  bool cancelDownload(int id) override {
    owl::jobs::DownloadManager* downloads = bridge_->downloads();
    return downloads && downloads->cancelById(id);
  }

  QJSValue downloadState(int id) const override {
    const owl::jobs::DownloadManager* downloads = bridge_->downloads();
    const std::optional<owl::jobs::DownloadManager::State> download =
        downloads ? downloads->state(id) : std::nullopt;
    if (!download) return QJSValue(QJSValue::NullValue);
    QJSEngine* engine = qjsEngine(this);
    QJSValue state = engine->newObject();
    state.setProperty(QStringLiteral("status"), jobStatus(download->status));
    state.setProperty(QStringLiteral("progress"), download->progress);
    state.setProperty(QStringLiteral("file"),
                      download->status == owl::jobs::DownloadManager::Done
                          ? download->file.toLocalFile()
                          : QString());
    state.setProperty(QStringLiteral("error"),
                      download->status == owl::jobs::DownloadManager::Failed
                          ? download->detail
                          : QString());
    QJSValue reduce(QJSValue::NullValue);
    // The client follows a download asked to be converted until its
    // conversion ends: once saved, it always gets one, waiting at first.
    if (download->status == owl::jobs::DownloadManager::Done &&
        download->reduce) {
      reduce = engine->newObject();
      const owl::jobs::ReduceManager* reducer = bridge_->reducer();
      if (reducer) {
        const owl::jobs::ReduceManager::Conversion conversion =
            reducer->conversionOf(download->file);
        reduce.setProperty(QStringLiteral("status"),
                           conversionStatus(conversion));
        reduce.setProperty(
            QStringLiteral("progress"),
            conversion.stage ==
                    owl::jobs::ReduceManager::Conversion::kConverting
                ? conversion.progress
                : -1.0);
      } else {
        reduce.setProperty(QStringLiteral("status"), QStringLiteral("failed"));
        reduce.setProperty(QStringLiteral("progress"), -1.0);
      }
    }
    state.setProperty(QStringLiteral("reduce"), reduce);
    return state;
  }

  bool ready() const override { return bridge_->downloads() != nullptr; }

  int underWay() const override {
    const owl::jobs::DownloadManager* downloads = bridge_->downloads();
    if (!downloads) return 0;
    // Those finished (or gone) drop out as they are counted.
    for (auto it = asked_.begin(); it != asked_.end();) {
      const std::optional<owl::jobs::DownloadManager::State> state =
          downloads->state(*it);
      if (state && (state->status == owl::jobs::DownloadManager::Queued ||
                    state->status == owl::jobs::DownloadManager::Running ||
                    state->status == owl::jobs::DownloadManager::Paused)) {
        ++it;
      } else {
        it = asked_.erase(it);
      }
    }
    return static_cast<int>(asked_.size());
  }

 private:
  const ScriptBridge* bridge_;
  const QString version_;
  /**
   * The ids of the downloads the script queued, while they may be under way.
   */
  mutable QSet<int> asked_;
  /** The pages of the files kept (POST /v1/known), from the first ask. */
  std::unique_ptr<KnownPosts> known_;
};

}  // namespace

ScriptBridge::ScriptBridge(QObject* parent)
    : QObject(parent),
      app_(new ManagerApp(this)),
      server_(new BridgeServer(app_, this)) {}

ScriptBridge::~ScriptBridge() {
  // Before the app it calls into.
  delete server_;
  server_ = nullptr;
}

void ScriptBridge::setDownloads(owl::jobs::DownloadManager* downloads) {
  if (downloads == downloads_) return;
  downloads_ = downloads;
  emit downloadsChanged();
}

void ScriptBridge::setReducer(owl::jobs::ReduceManager* reducer) {
  if (reducer == reducer_) return;
  reducer_ = reducer;
  emit reducerChanged();
}

void ScriptBridge::setDebug(DebugBridge* debug) {
  if (debug == debug_) return;
  debug_ = debug;
  // The protocol's engine must never collect it: QML made it.
  if (debug) QJSEngine::setObjectOwnership(debug, QJSEngine::CppOwnership);
  emit debugChanged();
  emit app_->debugChanged();
}

}  // namespace owl::connection::bridge

#include "moc_scriptbridge.cpp"  // IWYU pragma: keep
