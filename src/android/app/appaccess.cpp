// SPDX-License-Identifier: BSD-3-Clause

#include "appaccess.h"

#include <owl/external/qt/async/async.h>

#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <algorithm>
#include <iterator>
#include <string_view>

#include "addresses.h"

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace owl::android::app {

namespace {

struct Access {
  const char* key;
  const char* title;
  const char* detail;
};

/** In the order the panel shows them: what the app uses first. */
constexpr Access kAccesses[] = {
    {"media", QT_TRANSLATE_NOOP("AppAccess", "Videos, music and pictures"),
     QT_TRANSLATE_NOOP("AppAccess",
                       "To show and play the phone's media. Asked at start.")},
    {"battery", QT_TRANSLATE_NOOP("AppAccess", "Battery optimization off"),
     QT_TRANSLATE_NOOP("AppAccess",
                       "So Android doesn't stop playback, downloads and "
                       "conversions in the background. Asked at start.")},
    {"background", QT_TRANSLATE_NOOP("AppAccess", "Background activity"),
     QT_TRANSLATE_NOOP("AppAccess",
                       "Not restricted in the app's battery settings, for "
                       "the same. Asked at start.")},
    {"allFiles", QT_TRANSLATE_NOOP("AppAccess", "All files"),
     QT_TRANSLATE_NOOP("AppAccess",
                       "To rename, hide, paste and delete other apps' files. "
                       "Asked when one of those needs it.")},
    {"manageMedia", QT_TRANSLATE_NOOP("AppAccess", "Media management"),
     QT_TRANSLATE_NOOP("AppAccess",
                       "To move media to the trash without asking each time.")},
    {"writeSettings", QT_TRANSLATE_NOOP("AppAccess", "Modify system settings"),
     QT_TRANSLATE_NOOP("AppAccess",
                       "For the screen's brightness and "
                       "rotation while playing (later).")},
    {"usage", QT_TRANSLATE_NOOP("AppAccess", "Usage access"),
     QT_TRANSLATE_NOOP("AppAccess", "To see which app is in front (later).")},
    {"overlay", QT_TRANSLATE_NOOP("AppAccess", "Display over other apps"),
     QT_TRANSLATE_NOOP("AppAccess",
                       "For a floating player over other apps (later).")},
    {"pictureInPicture", QT_TRANSLATE_NOOP("AppAccess", "Picture-in-picture"),
     QT_TRANSLATE_NOOP("AppAccess",
                       "To keep a video playing in a small window.")},
    {"wifi", QT_TRANSLATE_NOOP("AppAccess", "Wi-Fi control"),
     QT_TRANSLATE_NOOP("AppAccess", "To turn Wi-Fi on for downloads (later).")},
    {"shizuku", QT_TRANSLATE_NOOP("AppAccess", "Shizuku"),
     QT_TRANSLATE_NOOP("AppAccess",
                       "For what Android allows only through "
                       "Shizuku (later). Needs Shizuku running.")},
};

/** Where Shizuku's is in the list, the last. */
constexpr qsizetype kShizuku = std::ssize(kAccesses) - 1;
static_assert(std::string_view(kAccesses[kShizuku].key) == "shizuku");

constexpr char kHelper[] = OWL_JNI_CLASS("AppAccess");

bool granted(const char* key) {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  const bool held = QJniObject::callStaticMethod<jboolean>(
      kHelper, "granted", "(Landroid/content/Context;Ljava/lang/String;)Z",
      QNativeInterface::QAndroidApplication::context().object(),
      QJniObject::fromString(QString::fromLatin1(key)).object<jstring>());
  env.checkAndClearExceptions();
  return held;
#else
  Q_UNUSED(key);
  return true;
#endif
}

}  // namespace

AppAccess::AppAccess(QObject* parent) : AppAccess(&granted, parent) {}

AppAccess::AppAccess(Reader reader, QObject* parent)
    : QObject(parent), reader_(reader) {
  for (const Access& access : kAccesses) {
    items_.append({QString::fromLatin1(access.key),
                   QCoreApplication::translate("AppAccess", access.title),
                   QCoreApplication::translate("AppAccess", access.detail),
                   false});
  }
  // A language switch: the titles again (eventFilter).
  if (QCoreApplication* app = QCoreApplication::instance()) {
    app->installEventFilter(this);
  }
  // Back from a Settings screen or Android's question: read them again.
  if (qGuiApp) {
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
              if (state == Qt::ApplicationActive && watched_) refresh();
            });
  }
}

void AppAccess::setWatched(bool watched) {
  if (watched_ == watched) return;
  watched_ = watched;
  emit watchedChanged();
  if (watched_) refresh();
}

void AppAccess::request(const QString& key) {
#ifdef Q_OS_ANDROID
  const bool known = std::ranges::any_of(
      items_, [&key](const AccessItem& it) { return it.key == key; });
  if (!known) return;
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([key] {
    QJniEnvironment env;
    QJniObject::callStaticMethod<void>(
        kHelper, "request", "(Landroid/app/Activity;Ljava/lang/String;)V",
        QNativeInterface::QAndroidApplication::context().object(),
        QJniObject::fromString(key).object<jstring>());
    env.checkAndClearExceptions();
  });
#else
  Q_UNUSED(key);
#endif
}

void AppAccess::refresh() {
  read(errand_, 0, kShizuku);
  read(shizuku_, kShizuku, items_.size());
}

void AppAccess::read(owl::async::Errand& errand, qsizetype first,
                     qsizetype end) {
  owl::external::qt::async::run(
      errand, this,
      [reader = reader_, first, end] {
        QList<bool> held;
        for (qsizetype i = first; i < end; ++i) {
          held.append(reader(kAccesses[i].key));
        }
        return held;
      },
      [this, first](const QList<bool>& held) {
        bool changed = false;
        for (qsizetype i = 0; i < held.size(); ++i) {
          bool& granted = items_[first + i].granted;
          changed = changed || granted != held[i];
          granted = held[i];
        }
        if (changed) emit itemsChanged();
      });
}

bool AppAccess::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::LanguageChange) {
    // items_ holds kAccesses in their order, one each.
    for (qsizetype i = 0; i < items_.size(); ++i) {
      items_[i].title =
          QCoreApplication::translate("AppAccess", kAccesses[i].title);
      items_[i].detail =
          QCoreApplication::translate("AppAccess", kAccesses[i].detail);
    }
    emit itemsChanged();
  }
  return QObject::eventFilter(watched, event);
}

}  // namespace owl::android::app

#include "moc_appaccess.cpp"  // IWYU pragma: keep
