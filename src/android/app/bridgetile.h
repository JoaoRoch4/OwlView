// SPDX-License-Identifier: BSD-3-Clause

#ifndef BRIDGETILE_H
#define BRIDGETILE_H

#include <QObject>

namespace owl::android::app {

/**
 * Image Board Helper's server as a tile of Android's quick settings, by the
 * flashlight's (the user, 2026-12-23: "Faz o server o ibh ser um titulo igual
 * lanterna. Só na versao release"): BridgeTile.kt's side in C++. The
 * BridgeServer has the one there is. Off Android nobody taps it.
 */
class BridgeTile : public QObject {
  Q_OBJECT

 public:
  explicit BridgeTile(QObject* parent = nullptr);
  ~BridgeTile() override;
  BridgeTile(const BridgeTile&) = delete;
  BridgeTile& operator=(const BridgeTile&) = delete;

  /** Lit while the server listens. */
  void show(bool listening);
  /**
   * Whether a tap on the tile opened the app, which had to be there for the
   * server to be; once per tap.
   */
  bool takeOpened();
  /**
   * Such an app out of the way again, once the server's service runs: on the
   * screen until then, or Android refuses the service.
   */
  void leave();

  /** A tap, from any thread: emits asked() on the tile's. */
  static void tap(bool on);

 signals:
  /** The user tapped the tile: the server on, or off. */
  void asked(bool on);
};

}  // namespace owl::android::app

#endif  // BRIDGETILE_H
