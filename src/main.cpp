// Copyright (C) 2021 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#include <owl/external/qt/async/thread.h>
#include <owl/fileinfo/tags.h>

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QtPlugin>
#include <memory>
#include <string_view>

#include "applog.h"
#include "apptranslator.h"
#include "appversion.h"
#include "boardlogins.h"
#include "deviceinfo.h"
#include "devoptions.h"
#include "drawtext.h"
#include "filebrowser.h"
#include "filetags.h"
#include "framehint.h"
#include "gpuformats.h"
#include "immersive.h"
#include "logcat.h"
#include "logfile.h"
#include "mainthread.h"
#include "mediadb.h"
#include "mediaindex.h"
#include "mediakind.h"
#include "modalthread.h"
#include "openwith.h"
#include "owl.h"
#include "preferences.h"
#include "resourceaddresses.h"
#include "seekpreview.h"
#include "settingswriter.h"
#include "stripreader.h"
#include "tagcache.h"
#include "tagscan.h"
#include "threadwatch.h"
#include "thumbservice.h"

/** AVIF pictures (src/media/formats/avifhandler.h), a static image format
 * plugin. */
Q_IMPORT_PLUGIN(AvifPlugin)
/** JPEG XL (src/media/formats/jxlhandler.h) and cameras' RAW photos
 * (src/media/formats/rawhandler.h). */
Q_IMPORT_PLUGIN(JxlPlugin)
Q_IMPORT_PLUGIN(RawPlugin)
#ifdef Q_OS_ANDROID
/** HEIC/HEIF through Android's decoder (src/media/formats/heifhandler.h). */
Q_IMPORT_PLUGIN(HeifPlugin)
#endif

// An exception ends the app, as in any Qt app.
// NOLINTNEXTLINE(bugprone-exception-escape)
Q_DECL_EXPORT int main(int argc, char* argv[]) {
  // Exiv2's XMP set up before any thread: its initialize() isn't
  // thread-safe, and the index's thread (the tags inside the files) and the
  // downloads' (writeTags) both read XMP.
  owl::fileinfo::setUpXmp();
  // The app's log (src/core/applog), from Qt's first message: its file
  // joins it at logfile::install(), its last lines are the log window's and
  // /debug/log's.
  owl::applog::AppLog::instance();
  // Every event counts for the threads' watchdog (ThreadWatch), a tap's too.
  owl::external::qt::async::WatchedApp<QGuiApplication> app(argc, argv);

  // The names the settings and the data folders are kept under. The
  // application's is the demo's, kept; the organization is Rocha since
  // OwlView 0.0.1 (the user's, QtProject before), which only a new app
  // could take: it moves the settings off Android (on Android the data
  // follows the package, com.rocha.owlview since then). What the user sees
  // is the display name, OwlView since 2026-11-28 (the user's: "o nome do
  // app agora é OwlView").
  QCoreApplication::setApplicationName("MediaPlayer Example");
  QGuiApplication::setApplicationDisplayName(QStringLiteral("OwlView"));
  QCoreApplication::setOrganizationName("Rocha");
  // The app's own (VERSION, appversion.h): the APK's versionName, the log's
  // first line, the info card.
  QCoreApplication::setApplicationVersion(owl::appversion::version());
  // The command line and the developer options (src/devoptions.h), applied
  // before anything reads the app's name (--scratch renames it).
  const owl::DevOptions options =
      owl::DevOptions::parse(owl::DevOptions::appArguments());
  options.apply();
  // The threads watched, to the very end: it is destroyed after everything
  // below, and names a thread still at work then.
  const owl::core::ThreadWatch thread_watch([](std::string_view name) {
    return name == owl::android::app::MainThread::kName
               ? owl::android::app::MainThread::where()
               : QString();
  });
  // This run's log on disk, with each line's severity (logfile.h): on
  // Android in the app's folder of the shared storage
  // (Android/data/<package>/files/logs), which adb and a computer reach.
  owl::logfile::install(owl::logfile::defaultFolder());
  // It starts with the phone's hardware and APIs, read by the log's thread.
  owl::applog::AppLog::instance().setHeader(
      owl::applog::AppLog::Header::of<&owl::core::deviceinfo::lines>());
  // Long strips past Qt's 256 MB once decoded, before the first picture.
  owl::media::formats::allowLargePictures();

  // The thumbnails (image://thumb/…): made before the engine, so it outlives
  // QML's last request; the provider and each response share it.
  // The settings panel's choices (Preferences): C++ reads them through
  // instance(), QML through the singleton, the same object.
  owl::Preferences preferences(nullptr);
  // The small settings' writes (TileLayout's views, HomeFeed's order), off
  // the GUI thread; made before the engine, gone after it.
  owl::core::SettingsWriter settings_writer;
  // The log's level, as the settings keep it, now and when it changes.
  owl::applog::AppLog::instance().setLevelName(preferences.logLevel());
  QObject::connect(
      &preferences, &owl::Preferences::logLevelChanged, &preferences,
      [&preferences] {
        owl::applog::AppLog::instance().setLevelName(preferences.logLevel());
      });
  // Android's own log of the app, into this one, at its level.
  owl::android::app::Logcat logcat;
  const auto captureLogcat = [&preferences, &logcat] {
    logcat.setLevel(preferences.captureLogcat()
                        ? preferences.logLevel()
                        : QString::fromLatin1(owl::applog::AppLog::kOff));
  };
  captureLogcat();
  QObject::connect(&preferences, &owl::Preferences::logLevelChanged,
                   &preferences, captureLogcat);
  QObject::connect(&preferences, &owl::Preferences::captureLogcatChanged,
                   &preferences, captureLogcat);
  // Android's own main thread under the same watch, while the log is on.
  const owl::android::app::MainThread android_main(preferences);
  // The whole app on the whole screen, as Settings → Appearance says.
  owl::applyImmersive(preferences.immersive());
  QObject::connect(
      &preferences, &owl::Preferences::immersiveChanged, &preferences,
      [&preferences] { owl::applyImmersive(preferences.immersive()); });
  // The player's sound, as loud as Settings → Playback says.
  owl::applySoundBoost(preferences.soundBoost());
  QObject::connect(
      &preferences, &owl::Preferences::soundBoostChanged, &preferences,
      [&preferences] { owl::applySoundBoost(preferences.soundBoost()); });
  const auto thumbs = std::make_shared<owl::ThumbService>();
  // Its pages compressed or plain, as the settings say, switched live.
  thumbs->setCompress(preferences.compressThumbs());
  QObject::connect(&preferences, &owl::Preferences::compressThumbsChanged,
                   thumbs.get(), [&preferences, &thumbs = *thumbs] {
                     thumbs.setCompress(preferences.compressThumbs());
                   });
  // The home screen's media (HomeFeed finds it), walked when it asks; made
  // before the engine, so it outlives the feed.
  // The app's database (media.db): what the walks find, for the drawer's
  // sort. Made before the index, which writes into it, so it outlives it.
  owl::MediaDb media_db(owl::MediaDb::defaultPath());
  // tags.bin, the tags window's first read: the database makes it again
  // after each write of tags, and the index's tags' pass checks it. Made
  // before the index: its worker writes tags until ~MediaIndex joins it, and
  // each write calls this cache, which must still be alive then.
  owl::TagCache tag_cache(&media_db);
  media_db.setTagsChanged([&tag_cache] { tag_cache.refresh(); });
  owl::MediaIndex media_index(
      owl::MediaIndex::rootsIn(owl::FileBrowser::storagePath()));
  // After each walk, the tags inside the files into the database, for the
  // search (also those of the files downloaded before it, and of those that
  // came another way, the Firefox's).
  media_index.setTagReader(&owl::readFileTags);
  QObject::connect(&media_index, &owl::MediaIndex::tagsPassEnded,
                   [&tag_cache] { tag_cache.refreshIfStale(); });
  // What the user gave the app for each image board, the script's
  // POST /v1/login: rule34's API key, for gallery-dl and the tags' API
  // (boards.json). Made before the downloads, which read it.
  owl::BoardLogins board_logins;
  // The tags of the files already kept, by rule34's API (Settings → Image
  // Board Helper): the files the index's last walk found; or a folder's,
  // every level down (Settings → Files). The tags inside a file first.
  owl::TagScan tag_scan(nullptr);
  tag_scan.setTagReader(&owl::readFileTags);
  // "Redo all" walks the index again into the new database first.
  tag_scan.setIndex(&media_index);
  tag_scan.setSource([&media_index] {
    QStringList paths;
    for (const auto& medium : media_index.media()) {
      if (medium.source.isLocalFile())
        paths.append(medium.source.toLocalFile());
    }
    return paths;
  });
  // The windows' threads that were still reading when they closed end here:
  // after the QML, before the database and the caches they read.
  const auto modal_threads =
      qScopeGuard([] { owl::core::ModalThread::finishAll(); });
  // Every text as its TrueType curves, sharp at any size (DrawText): before
  // the QML makes its first one.
  owl::DrawText::drawEveryTextAsCurves();
  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral(OWL_THUMB_PROVIDER),
                          new owl::ThumbProvider(thumbs));
  // A long picture's blocks of 256 rows (ComicView, LongPicture).
  engine.addImageProvider(QStringLiteral(OWL_STRIP_PROVIDER),
                          new owl::StripProvider(owl::StripReader::shared()));
  // The frame under a finger that seeks (SeekPreview).
  engine.addImageProvider(QStringLiteral(OWL_SEEK_PROVIDER),
                          new owl::SeekProvider);
  QObject::connect(&engine, &QQmlApplicationEngine::quit, &app,
                   &QGuiApplication::quit);
  // The texts in the language of the settings (Preferences::language),
  // before the QML loads; switched live, the engine retranslating.
  const owl::AppTranslator translator(preferences, engine);

  // Another app's "Open with" when the command line names nothing.
  const QUrl source =
      options.source.isEmpty() ? owl::OpenWith::startUrl() : options.source;
  engine.setInitialProperties({{"source", source}, {"browse", options.browse}});
  engine.loadFromModule("Ui", "Main");
  // Android's performance hints for the window's frames.
  if (!engine.rootObjects().isEmpty()) {
    if (auto* window =
            qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
      new owl::FrameHint(window);  // The window's child: it goes with it.
      // What the GPU samples, for the thumbnails' pages (ASTC or RGBA).
      owl::media::thumbs::gpuformats::watch(window);
      // Qt shows its window in the normal state first, which brings the
      // system bars and the room for the camera back (FullScreen.kt): once
      // it has drawn, the whole app on the whole screen again.
      QObject::connect(
          window, &QQuickWindow::frameSwapped, &preferences,
          [&preferences] { owl::applyImmersive(preferences.immersive()); },
          static_cast<Qt::ConnectionType>(Qt::QueuedConnection |
                                          Qt::SingleShotConnection));
    }
  }

  return app.exec();
}
