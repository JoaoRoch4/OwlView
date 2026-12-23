// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPEXIT_H
#define APPEXIT_H

/**
 * @file
 * Closing the whole app, from the app or from Android's side (the user,
 * 2026-12-07: "encerra o processo do app, limpa a memória e fecha o
 * server"): the Image Board Helper server's notification has a Close (the
 * Kotlin's AppExit.kt), and a button of the app may call closeApp() too.
 */
namespace owl::android::app {

/**
 * Ends the app. It quits Qt's event loop, so main()'s objects go as they
 * always do: the lists saved (StateFile waits for its writes), the server
 * closed. On Android the process then goes, at the very end of
 * ~QCoreApplication, with all it held: its services stopped, its task out of
 * the recent apps (AppExit.kt's endProcess()). Off Android quitting is all.
 * On the GUI thread; asking again changes nothing.
 */
void closeApp();

/**
 * Ends the app as closeApp() does and starts it again in a new process
 * (RestartActivity.kt): Android opens a USB drive only to a process that
 * started with "All files access" (the user, 2026-12-23). Off Android it only
 * quits. On the GUI thread, with the app on screen.
 */
void restartApp();

/**
 * Lets Android's side ask for closeApp(): registers AppExit.kt's native
 * quitApp(), which posts closeApp() to Qt's thread. Once is enough, and
 * again does nothing. Nothing off Android.
 */
void registerAppExit();

}  // namespace owl::android::app

#endif  // APPEXIT_H
