// SPDX-License-Identifier: BSD-3-Clause

#ifndef OPENWITH_H
#define OPENWITH_H

#include <qqmlregistration.h>

#include <QObject>
#include <QUrl>

namespace owl::android::app {

/**
 * "Open with" from other apps: the files and stream links Android hands the
 * app (ACTION_VIEW, through the manifest's filters), as URLs to play, and the
 * links shared to it (ACTION_SEND, the share sheet's "Download video" and
 * "Play video"). A stream link whose PlayerActivity.EXTRA_MODE asks for it
 * (Image Board Helper's ⬇ App and ⚡ 1080p) is downloaded instead, and
 * converted afterwards for "reduce". A
 * content:// URI that stands for a file in the shared storage (the gallery's
 * MediaStore ones, the Files app's) becomes that file's path, so it has its
 * name, its folder and the item menu's file actions, and plays again after a
 * restart (the app has "All files access"); any other stays as it is, read
 * through the grant that came with it. The start's intent is read by
 * main.cpp; one that comes while the app runs reaches PlayerActivity.kt,
 * which passes it here.
 */
class OpenWith : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  explicit OpenWith(QObject* parent = nullptr);
  ~OpenWith() override;

  /**
   * What the app was started to open (a file, or a link shared to "Play
   * video"); empty for a plain start.
   */
  static QUrl startUrl();
  /**
   * The link the app was started to download ("Download video", or a link
   * opened with EXTRA_MODE); empty otherwise.
   */
  Q_INVOKABLE static QString startDownload();
  /**
   * Whether that download is to be converted to 1080p (EXTRA_MODE "reduce").
   */
  Q_INVOKABLE static bool startReduce();
  /**
   * That download's post, from the intent's POST_URL extra; empty if
   * missing or when the app wasn't started to download a link. Three
   * strings and not a list: the QML compiler can't look into a list a
   * singleton's call returns.
   */
  Q_INVOKABLE static QString startPostUrl();
  /** The same, its POST_SITE extra (the site's host). */
  Q_INVOKABLE static QString startPostSite();
  /** The same, its POST_ID extra. */
  Q_INVOKABLE static QString startPostId();
  /**
   * Whether the app was started for its settings ("Additional settings in
   * the app" in the system's App info: APPLICATION_PREFERENCES).
   */
  Q_INVOKABLE static bool startSettings();
  /**
   * The place the app was started at, from an entry of its own in the
   * manifest: "gallery", "music" or "files"; or from a notification's tap,
   * "downloads", "conversions" or "player"; empty for any other start.
   */
  Q_INVOKABLE static QString startPlace();
  /**
   * The title startUrl() came with (Intent.EXTRA_TITLE); empty without one.
   * The Image Board Helper sends `rule34 <post>`.
   */
  Q_INVOKABLE static QString startTitle();
  /**
   * Whether startUrl() asks first, to watch or download it (linkprompt.h):
   * a web link opened from another app, not the Image Board Helper's.
   */
  Q_INVOKABLE static bool startAsks();
  /**
   * The first http(s) link in text (a share often puts a title first);
   * empty if none.
   */
  static QString linkIn(const QString& text);
  /**
   * After "Download video": a short message, and the app the link came from
   * back on screen.
   */
  Q_INVOKABLE static void returnToSender(const QString& message);
  /** A shared-storage content:// URI as the file's URL; else url itself. */
  static QUrl resolve(const QUrl& url);

 signals:
  /**
   * A file or link handed over while the app runs, with the title it came
   * with (the Image Board Helper's); empty without one. ask: a web link
   * opened from another app (linkprompt.h), asked whether to watch or
   * download it before it plays.
   */
  void opened(const QUrl& url, const QString& title, bool ask);
  /**
   * A link shared to "Download video", or opened with EXTRA_MODE, while the
   * app runs; empty if the shared text held none. reduce: convert it to 1080p
   * once saved, if past the hardware decoder. postUrl, postSite and postId:
   * the image board's post the intent said it is (empty without).
   */
  void downloadRequested(const QString& link, bool reduce,
                         const QString& postUrl, const QString& postSite,
                         const QString& postId);
  /** The system's App info asked for the app's settings while it runs. */
  void settingsAsked();
  /** One of those entries opened while the app runs (startPlace's names). */
  void placeAsked(const QString& place);
};

}  // namespace owl::android::app

#endif  // OPENWITH_H
