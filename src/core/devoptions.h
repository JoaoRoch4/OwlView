// SPDX-License-Identifier: BSD-3-Clause

#ifndef DEVOPTIONS_H
#define DEVOPTIONS_H

#include <QString>
#include <QStringList>
#include <QUrl>

namespace owl::core {

/**
 * The command line main() reads before anything else starts: the URL to
 * play and --browse, which go to Main.qml, and the developer options, for
 * tests. A release build ignores am start's applicationArguments extra, so
 * on Android they also come in an extra of their own:
 * `am start -n ... --es devArgs "--scratch --rhi=vulkan <url>"`
 */
struct DevOptions {
  /**
   * The first positional argument (a path from the current folder);
   * empty when none.
   */
  QUrl source;
  /** Open the file browser at start. */
  bool browse = false;
  /** A separate saved session (playlist and positions). */
  bool scratch = false;
  /** Decode in software, without MediaCodec. */
  bool sw_decode = false;
  /** Qt Quick's graphics API (QSG_RHI_BACKEND); empty: Qt's own. */
  QString rhi;
  /** The debug bridge (`/debug/…`), in every app. */
  bool debug_bridge = false;

  /**
   * arguments as the parser reads them (the program's name first);
   * --help and --version print and exit, as QCommandLineParser::process.
   */
  static DevOptions parse(const QStringList& arguments);
  /** The app's arguments, with Android's devArgs extra on the end. */
  static QStringList appArguments();
  /**
   * What they change before the app starts: Qt's environment and, with
   * --scratch, the application name (so other settings files); the debug
   * bridge's token. Before Preferences, MediaDb and anything that reads the
   * app's name or folders.
   */
  void apply() const;
  /**
   * A debug bridge token the app draws when none was written: 24 letters
   * and digits, without the ones mistaken for each other.
   */
  static QString drawToken();
};

}  // namespace owl::core

#endif  // DEVOPTIONS_H
